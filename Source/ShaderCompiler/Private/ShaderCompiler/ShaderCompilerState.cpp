/**
 * @file ShaderCompilerState.cpp
 * @brief Implements the synchronous compilation pipeline.
 */

#include <Algo/ForEach.hpp>
#include <HAL/PlatformTime.hpp>
#include <Templates/Hash.hpp>

#include <ShaderCompiler/ShaderCompilerState.hpp>

namespace
{

constexpr Lumen::USize ShaderCacheEntryCapacity = 512U;

} // namespace

/**
 * Public
 */

Lumen::FShaderCompilerState::FShaderCompilerState ( FShaderCompilerConfig InConfig ) noexcept : Config( std::move( InConfig ) )
{
    if ( not Config.Backend.IsValid() )
    {
        Config.Backend = MakeShaderSourceBackend();
    }
    if ( not Config.Cache.IsValid() )
    {
        Config.Cache = TSharedPtr<FShaderCompileCache>( MakeShareable( new FShaderCompileCache( ShaderCacheEntryCapacity ) ) );
    }
}

/* */

Lumen::FShaderCompileResult Lumen::FShaderCompilerState::Compile ( const FShaderCompileInput &InInput ) noexcept
{
    if ( InInput.VirtualSourceFile.empty() )
    {
        return MakeUnexpected( MakeShaderError( EShaderIssueCode::InvalidInput, "Empty shader source file name." ) );
    }

    const Float64 BeginSeconds = HAL::FPlatformTime::Seconds();
    LUMEN_EXPECT( Preprocessed, Preprocessor.Run( InInput, Config.GetFileSystem() ) );
    const Float64 PreprocessSeconds = HAL::FPlatformTime::Seconds() - BeginSeconds;
    const USize SourceBytes         = Preprocessed.Source.size();

    const UInt64 Key = ComputeCacheKey( InInput, Preprocessed );
    if ( not HasAnyFlags( InInput.Flags, EShaderCompileFlags::SkipCache ) )
    {
        if ( const TOptional<FShaderCompileOutputRef> Cached = Config.Cache->Find( Key ) )
        {
            RecordCacheAccess( true );
            return *Cached;
        }
    }
    RecordCacheAccess( false );

    FShaderCompileOutput Output;
    LUMEN_TRY( FShaderReflectionParser::Parse( Preprocessed.Source, Preprocessed, InInput.Stage, InInput.Flags,
                                               Output.ParameterMap, Output.ResourceTable, Output.Inputs, Output.Outputs,
                                               Output.bHasEntryPoint, Output.Diagnostics, InInput.InlineConstantBlockName ) );

    const Float64 TranslateBegin = HAL::FPlatformTime::Seconds();
    LUMEN_EXPECT( Translated, Config.Backend->Translate( InInput, Preprocessed ) );
    const Float64 TranslateSeconds = HAL::FPlatformTime::Seconds() - TranslateBegin;

    Translated.ParameterMap            = std::move( Output.ParameterMap );
    Translated.ResourceTable           = std::move( Output.ResourceTable );
    Translated.Inputs                  = std::move( Output.Inputs );
    Translated.Outputs                 = std::move( Output.Outputs );
    Translated.bHasEntryPoint          = Output.bHasEntryPoint;
    const TVector<FStringView> Kernels = FShaderReflectionParser::FindPragmaNames( Preprocessed.Source, "#pragma lumen_kernel" );
    Translated.KernelName              = Kernels.empty() ? FString{} : FString( Kernels.front() );
    Algo::ForEach( FShaderReflectionParser::FindPragmaNames( Preprocessed.Source, "#pragma lumen_program" ),
                   [&Translated] ( const FStringView InName ) noexcept
    {
        Translated.ProgramNames.emplace_back( InName );
    } );
    Algo::ForEach( Preprocessed.Diagnostics, [&Translated] ( const FShaderDiagnostic &InDiagnostic ) noexcept
    {
        Translated.Diagnostics.push_back( InDiagnostic );
    } );
    Algo::ForEach( Output.Diagnostics, [&Translated] ( FShaderDiagnostic &InDiagnostic ) noexcept
    {
        Translated.Diagnostics.push_back( std::move( InDiagnostic ) );
    } );
    Translated.Dependencies = Preprocessed.Dependencies;
    if ( HasAnyFlags( InInput.Flags, EShaderCompileFlags::KeepPreprocessed ) )
    {
        Translated.Preprocessed.Emplace( std::move( Preprocessed ) );
    }

    TSharedRef<FShaderCompileOutput> Final = MakeShared<FShaderCompileOutput>( std::move( Translated ) );
    if ( not HasAnyFlags( InInput.Flags, EShaderCompileFlags::SkipCache ) )
    {
        Config.Cache->Store( Key, FShaderCompileOutputRef( Final ) );
    }

    RecordTimings( PreprocessSeconds, TranslateSeconds, SourceBytes, Final->Code.size() );
    return FShaderCompileOutputRef( Final );
}

/* */

Lumen::FShaderCompileStats Lumen::FShaderCompilerState::GetAggregateStats () const noexcept
{
    const HAL::TSharedLock<HAL::FPlatformSharedMutex> Lock( Mutex );
    return Aggregate;
}

/* */

void Lumen::FShaderCompilerState::ClearCache () noexcept
{
    Config.Cache->Clear();
}

/**
 * Private
 */

Lumen::UInt64 Lumen::FShaderCompilerState::ComputeCacheKey ( const FShaderCompileInput &InInput,
                                                             const FShaderPreprocessOutput &InPreprocessed ) const noexcept
{
    UInt64 Hash = FHash::StringHash( InInput.VirtualSourceFile );
    Hash        = FHash::HashCombine( Hash, FHash::StringHash( InPreprocessed.Source ) );
    Hash        = FHash::HashCombine( Hash, FHash::StringHash( Config.Backend->GetName() ) );
    Hash        = FHash::HashCombine( Hash, FHash::StringHash( InInput.EntryPoint ) );
    Hash        = FHash::HashCombine( Hash, FHash::StringHash( InInput.InlineConstantBlockName ) );
    Hash        = FHash::HashCombine( Hash, static_cast<UInt64>( InInput.Stage ) );
    Hash        = FHash::HashCombine( Hash, static_cast<UInt64>( InInput.Flags ) );
    return Hash;
}

/* */

void Lumen::FShaderCompilerState::RecordCacheAccess ( const Bool bInHit ) noexcept
{
    const HAL::TUniqueLock<HAL::FPlatformSharedMutex> Lock( Mutex );
    if ( bInHit )
    {
        ++Aggregate.CacheHits;
    }
    else
    {
        ++Aggregate.CacheMisses;
    }
}

/* */

void Lumen::FShaderCompilerState::RecordTimings ( const Float64 InPreprocessSeconds,
                                                  const Float64 InTranslateSeconds,
                                                  const USize InSourceBytes,
                                                  const USize InOutputBytes ) noexcept
{
    const HAL::TUniqueLock<HAL::FPlatformSharedMutex> Lock( Mutex );
    Aggregate.PreprocessSeconds += InPreprocessSeconds;
    Aggregate.TranslateSeconds += InTranslateSeconds;
    Aggregate.SourceBytes += InSourceBytes;
    Aggregate.OutputBytes += InOutputBytes;
}
