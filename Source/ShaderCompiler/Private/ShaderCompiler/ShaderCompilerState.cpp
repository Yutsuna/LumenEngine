/**
 * @file ShaderCompilerState.cpp
 * @brief Implements the synchronous compilation pipeline.
 */

#include <Algo/ForEach.hpp>
#include <HAL/PlatformTime.hpp>
#include <Templates/Hash.hpp>

#include <ShaderCompiler/ShaderCompilerState.hpp>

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
        Config.Cache = MakeShaderMemoryCache();
    }
}

Lumen::UInt64 Lumen::FShaderCompilerState::ComputeCacheKey ( const FShaderCompileInput &InInput,
                                                             const FShaderPreprocessOutput &InPreprocessed ) const noexcept
{
    /**
     * INFO: The preprocessed source already contains the define prelude and every included file,
     * so hashing the definitions and include map again would be redundant.
     */
    UInt64 Hash = FHash::StringHash( InInput.VirtualSourceFile );
    Hash        = FHash::HashCombine( Hash, FHash::StringHash( InPreprocessed.Source ) );
    Hash        = FHash::HashCombine( Hash, FHash::StringHash( Config.Backend->GetName() ) );
    Hash        = FHash::HashCombine( Hash, FHash::StringHash( InInput.EntryPoint ) );
    Hash        = FHash::HashCombine( Hash, static_cast<UInt64>( InInput.Stage ) );
    Hash        = FHash::HashCombine( Hash, static_cast<UInt64>( InInput.Flags ) );
    return Hash;
}

void Lumen::FShaderCompilerState::RecordCacheHit () noexcept
{
    HAL::TUniqueLock<HAL::FPlatformSharedMutex> Lock( Mutex );
    ++Aggregate.CacheHits;
}

void Lumen::FShaderCompilerState::RecordCacheMiss () noexcept
{
    HAL::TUniqueLock<HAL::FPlatformSharedMutex> Lock( Mutex );
    ++Aggregate.CacheMisses;
}

void Lumen::FShaderCompilerState::RecordTimings ( const Float64 InPreprocessSeconds,
                                                  const Float64 InTranslateSeconds,
                                                  const USize InSourceBytes,
                                                  const USize InOutputBytes ) noexcept
{
    HAL::TUniqueLock<HAL::FPlatformSharedMutex> Lock( Mutex );
    Aggregate.PreprocessSeconds += InPreprocessSeconds;
    Aggregate.TranslateSeconds += InTranslateSeconds;
    Aggregate.SourceBytes += InSourceBytes;
    Aggregate.OutputBytes += InOutputBytes;
}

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
            RecordCacheHit();
            return *Cached;
        }
    }
    RecordCacheMiss();

    auto Output = MakeShared<FShaderCompileOutput>();
    LUMEN_TRY_EXPECT_ERROR( FShaderReflectionParser::Parse( Preprocessed.Source, Preprocessed, InInput.Stage, InInput.Flags,
                                                            Output->ParameterMap, Output->ResourceTable, Output->Diagnostics ) );

    const Float64 TranslateBegin = HAL::FPlatformTime::Seconds();
    LUMEN_EXPECT( Translated, Config.Backend->Translate( InInput, Preprocessed ) );
    const Float64 TranslateSeconds = HAL::FPlatformTime::Seconds() - TranslateBegin;

    Translated.ParameterMap  = std::move( Output->ParameterMap );
    Translated.ResourceTable = std::move( Output->ResourceTable );
    Algo::ForEach( Output->Diagnostics, [&Translated] ( FShaderDiagnostic &InDiagnostic ) noexcept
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

Lumen::FShaderCompileStats Lumen::FShaderCompilerState::GetAggregateStats () const noexcept
{
    HAL::TSharedLock<HAL::FPlatformSharedMutex> Lock( Mutex );
    return Aggregate;
}

void Lumen::FShaderCompilerState::ClearCache () noexcept
{
    Config.Cache->Clear();
}
