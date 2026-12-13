/**
 * @file ShaderProgramLoader.cpp
 * @brief Implements the declarative shader program loader.
 */

#include <Algo/Any.hpp>
#include <Algo/Sort.hpp>
#include <Filesystem/Directory.hpp>
#include <Filesystem/FilesystemUtils.hpp>
#include <Filesystem/Path.hpp>

#include <ShaderCompiler/ShaderProgramAssembler.hpp>
#include <ShaderCompiler/ShaderProgramInput.hpp>
#include <ShaderCompiler/ShaderProgramLoader.hpp>
#include <ShaderCompiler/ShaderProgramLoaderState.hpp>

#include <String/StringUtils.hpp>

#include <Templates/Optional.hpp>

/**
 * Private
 */

namespace
{

[[nodiscard]] Lumen::FString ProgramFileName ( const Lumen::FShaderProgramDesc &InProgram,
                                               const Lumen::FString &InExplicitFile,
                                               const Lumen::AnsiChar *InExtension ) noexcept
{
    if ( not InExplicitFile.empty() )
    {
        return InExplicitFile;
    }
    Lumen::FString FileName = InProgram.Name;
    FileName += InExtension;
    return FileName;
}

/* */

[[nodiscard]] Lumen::TOptional<Lumen::FString> ResolveProgramFile ( const Lumen::FShaderProgramLoaderState &InState,
                                                                    const Lumen::FStringView InFileName ) noexcept
{
    if ( InState.SearchRoots.empty() )
    {
        return Lumen::TOptional<Lumen::FString>( Lumen::FString( InFileName ) );
    }
    const Lumen::TOptional<Lumen::Filesystem::FPath> Resolved = Lumen::Filesystem::ResolveExistingPath(
        InState.CompilerConfig.GetFileSystem(), InFileName, Lumen::FStringView{}, InState.SearchRoots );
    if ( not Resolved ) [[unlikely]]
    {
        return {};
    }
    return Lumen::TOptional<Lumen::FString>( Resolved->ToString() );
}

/* */

[[nodiscard]] Lumen::TOptional<Lumen::Filesystem::FPath>
ResolveProgramDirectory ( const Lumen::FShaderProgramLoaderState &InState, const Lumen::FStringView InDirectory ) noexcept
{
    if ( InDirectory.empty() )
    {
        return {};
    }
    const Lumen::Filesystem::FPath DirectPath( InDirectory );
    if ( Lumen::Filesystem::FDirectory::Exists( DirectPath ) )
    {
        return Lumen::TOptional<Lumen::Filesystem::FPath>( DirectPath );
    }
    for ( const Lumen::FString &Root : InState.SearchRoots )
    {
        const Lumen::Filesystem::FPath Candidate = Lumen::Filesystem::FPath( Root ) / InDirectory;
        if ( Lumen::Filesystem::FDirectory::Exists( Candidate ) )
        {
            return Lumen::TOptional<Lumen::Filesystem::FPath>( Candidate );
        }
    }
    return {};
}

/* */

void AppendDependencies ( Lumen::TVector<Lumen::FString> &InOutDependencies,
                          const Lumen::TVector<Lumen::FString> &InNewDependencies ) noexcept
{
    for ( const Lumen::FString &Dependency : InNewDependencies )
    {
        const Lumen::Bool bAlreadyPresent =
            Lumen::Algo::AnyOf( InOutDependencies, [&Dependency] ( const Lumen::FString &InExisting ) noexcept -> Lumen::Bool
        {
            return InExisting == Dependency;
        } );
        if ( not bAlreadyPresent )
        {
            InOutDependencies.push_back( Dependency );
        }
    }
}

/* */

[[nodiscard]] Lumen::TOptional<Lumen::ERenderShaderStage> InferStageFromPath ( const Lumen::FStringView InPath ) noexcept
{
    if ( InPath.ends_with( ".vert" ) )
    {
        return Lumen::TOptional<Lumen::ERenderShaderStage>( Lumen::ERenderShaderStage::Vertex );
    }
    if ( InPath.ends_with( ".frag" ) )
    {
        return Lumen::TOptional<Lumen::ERenderShaderStage>( Lumen::ERenderShaderStage::Pixel );
    }
    return {};
}

/* */

[[nodiscard]] Lumen::TExpected<Lumen::TVector<Lumen::FString>, Lumen::FShaderCompileError>
CollectStageFiles ( const Lumen::FShaderProgramLoaderState &InState, const Lumen::FPathTracingProgramDesc &InProgram ) noexcept
{
    if ( not InProgram.StageFiles.empty() )
    {
        Lumen::TVector<Lumen::FString> ResolvedFiles;
        ResolvedFiles.reserve( InProgram.StageFiles.size() );
        for ( const Lumen::FString &StageFile : InProgram.StageFiles )
        {
            LUMEN_OPTIONAL_AS( Resolved, ResolveProgramFile( InState, StageFile ),
                               Lumen::MakeShaderError( Lumen::EShaderIssueCode::SourceNotFound,
                                                       "Path tracing shader stage was not found: ", StageFile ) );
            ResolvedFiles.push_back( Resolved );
        }
        return ResolvedFiles;
    }

    LUMEN_OPTIONAL_AS( ResolvedDir, ResolveProgramDirectory( InState, InProgram.ProgramsDirectory ),
                       Lumen::MakeShaderError( Lumen::EShaderIssueCode::SourceNotFound,
                                               "Path tracing shader directory was not found: ", InProgram.ProgramsDirectory ) );

    Lumen::TVector<Lumen::FString> Discovered;
    const Lumen::TExpected<void, Lumen::Filesystem::EFileError> Listed = Lumen::Filesystem::FDirectory::ForEachEntry(
        ResolvedDir, false,
        [&Discovered] ( const Lumen::Filesystem::FPath &InEntryPath, const Lumen::Bool bInIsDirectory ) noexcept
    {
        if ( not bInIsDirectory and InferStageFromPath( InEntryPath.ToString() ).HasValue() )
        {
            Discovered.push_back( InEntryPath.ToString() );
        }
    } );
    if ( not Listed ) [[unlikely]]
    {
        return Lumen::MakeUnexpected(
            Lumen::MakeShaderError( Lumen::EShaderIssueCode::SourceNotFound,
                                    "Failed to enumerate path tracing shader directory: ", ResolvedDir.ToString() ) );
    }

    Lumen::Algo::Sort( Discovered );
    return Discovered;
}

/* */

[[nodiscard]] Lumen::FShaderCompileInput MakePathTracingStageInput ( const Lumen::FShaderProgramLoaderState &InState,
                                                                     const Lumen::FPathTracingProgramDesc &InProgram,
                                                                     const Lumen::FStringView InStageFile,
                                                                     const Lumen::ERenderShaderStage InStage ) noexcept
{
    Lumen::FShaderProgramDesc ProgramDesc;
    ProgramDesc.Name               = InProgram.Name;
    ProgramDesc.EntryPoint         = InProgram.EntryPoint;
    ProgramDesc.IncludeDirectories = InProgram.IncludeDirectories;
    ProgramDesc.Defines            = InProgram.Defines;
    ProgramDesc.VirtualIncludes    = InProgram.VirtualIncludes;

#ifdef LUMEN_BUILD_DEBUG
    if ( not ProgramDesc.Defines.contains( "LUMEN_PT_VALIDATE_ACCESS" ) and
         not InState.Environment.Definitions.contains( "LUMEN_PT_VALIDATE_ACCESS" ) )
    {
        ProgramDesc.Defines.insert_or_assign( "LUMEN_PT_VALIDATE_ACCESS", "1" );
    }
#endif

    return Lumen::MakeShaderCompileInput( ProgramDesc, InStageFile, InStage, InState.Environment, InState.SearchRoots,
                                          InProgram.InlineBlockName );
}

/* */

[[nodiscard]] Lumen::TVector<Lumen::UInt32> ExtractSortedStorageSlots ( const Lumen::FShaderCompileOutput &InOutput ) noexcept
{
    Lumen::TVector<Lumen::FShaderStorageBufferBinding> Sorted = InOutput.ResourceTable.StorageBuffers;
    Lumen::Algo::Sort( Sorted,
                       [] ( const Lumen::FShaderStorageBufferBinding &InLeft,
                            const Lumen::FShaderStorageBufferBinding &InRight ) noexcept -> Lumen::Bool
    {
        return InLeft.Slot < InRight.Slot;
    } );

    Lumen::TVector<Lumen::UInt32> Slots;
    Slots.reserve( Sorted.size() );
    for ( const Lumen::FShaderStorageBufferBinding &Binding : Sorted )
    {
        Slots.push_back( Binding.Slot );
    }
    return Slots;
}

/* */

/** @brief Reflected sampler units of one stage in increasing order; the caller validated their count. */
template <Lumen::USize Count>
[[nodiscard]] Lumen::TArray<Lumen::UInt32, Count>
ExtractSortedTextureSlots ( const Lumen::FShaderCompileOutput &InOutput ) noexcept
{
    Lumen::TArray<Lumen::UInt32, Count> Slots{};
    for ( Lumen::USize Index = 0ULL; Index < Count; ++Index )
    {
        Slots[Index] = InOutput.ResourceTable.Bindings[Index].Slot;
    }
    Lumen::Algo::Sort( Slots, [] ( const Lumen::UInt32 InLeft, const Lumen::UInt32 InRight ) noexcept -> Lumen::Bool
    {
        return InLeft < InRight;
    } );
    return Slots;
}

} // namespace

/**
 * Public
 */

Lumen::FShaderProgramLoader::FShaderProgramLoader ( FShaderProgramLoaderConfig InConfig ) noexcept
    : State( MakeUnique<FShaderProgramLoaderState>() )
{
    State->CompilerConfig = InConfig.Compiler;
    State->Compiler       = MakeUnique<FShaderCompiler>( InConfig.Compiler );
    State->Environment    = std::move( InConfig.Environment );
    State->SearchRoots    = std::move( InConfig.SearchRoots );
}

/* */

Lumen::FShaderProgramLoader::~FShaderProgramLoader () noexcept = default;

/* */

Lumen::FShaderSetResult Lumen::FShaderProgramLoader::LoadShaderSet ( const FStringView InProgramName ) noexcept
{
    FShaderProgramDesc Desc;
    Desc.Name = FString( InProgramName );
    return LoadProgram( Desc, false );
}

/* */

Lumen::FShaderSetResult Lumen::FShaderProgramLoader::LoadForwardPassShaderSet ( const FStringView InProgramName ) noexcept
{
    FShaderProgramDesc Desc;
    Desc.Name = FString( InProgramName );
    return LoadProgram( Desc, true );
}

/* */

Lumen::FShaderSetResult Lumen::FShaderProgramLoader::LoadShaderSet ( const FShaderProgramDesc &InProgram ) noexcept
{
    return LoadProgram( InProgram, false );
}

/* */

Lumen::FShaderSetResult Lumen::FShaderProgramLoader::LoadForwardPassShaderSet ( const FShaderProgramDesc &InProgram ) noexcept
{
    return LoadProgram( InProgram, true );
}

/* */

Lumen::FPathTracingShaderSetResult
Lumen::FShaderProgramLoader::LoadPathTracingShaderSet ( const FPathTracingProgramDesc &InProgram ) noexcept
{
    if ( InProgram.Name.empty() ) [[unlikely]]
    {
        return MakeUnexpected( MakeShaderError( EShaderIssueCode::InvalidInput, "A path tracing program has no name." ) );
    }
    if ( InProgram.EntryPoint.empty() ) [[unlikely]]
    {
        return MakeUnexpected( MakeShaderError( EShaderIssueCode::InvalidInput, "A path tracing program has no entry point." ) );
    }
    if ( State->PathTracingPrograms.contains( InProgram.Name ) ) [[unlikely]]
    {
        return MakeUnexpected(
            MakeShaderError( EShaderIssueCode::InvalidInput, "Duplicate path tracing program name: ", InProgram.Name ) );
    }

    LUMEN_EXPECT( StageFiles, CollectStageFiles( *State, InProgram ) );

    FShaderCompileOutputRef VertexOutput;
    FShaderCompileOutputRef AccumulateOutput;
    FShaderCompileOutputRef ResolveOutput;
    UInt32 VertexCount     = 0U;
    UInt32 AccumulateCount = 0U;
    UInt32 ResolveCount    = 0U;

    for ( const FString &StageFile : StageFiles )
    {
        const TOptional<ERenderShaderStage> Stage = InferStageFromPath( StageFile );
        if ( not Stage )
        {
            continue;
        }

        const FShaderCompileInput Input = MakePathTracingStageInput( *State, InProgram, StageFile, *Stage );
        LUMEN_EXPECT( Compiled, State->Compiler->Compile( Input ) );

        if ( Compiled->Stage == ERenderShaderStage::Vertex )
        {
            VertexOutput = Compiled;
            ++VertexCount;
        }
        else if ( Compiled->Stage == ERenderShaderStage::Pixel )
        {
            if ( not Compiled->ResourceTable.StorageBuffers.empty() )
            {
                AccumulateOutput = Compiled;
                ++AccumulateCount;
            }
            else
            {
                ResolveOutput = Compiled;
                ++ResolveCount;
            }
        }
    }

    if ( VertexCount != 1U or AccumulateCount != 1U or ResolveCount != 1U ) [[unlikely]]
    {
        return MakeUnexpected( MakeShaderError(
            EShaderIssueCode::InvalidInput,
            "Path tracing shader set requires exactly one vertex, accumulation pixel and resolve pixel stage." ) );
    }

    LUMEN_TRY( ValidatePathTracingShaderProgram( InProgram.Name, InProgram, *VertexOutput, *AccumulateOutput, *ResolveOutput ) );

    FRenderPathTracingShaderSet ShaderSet;
    ShaderSet.VertexBytecode          = VertexOutput->Code;
    ShaderSet.AccumulatePixelBytecode = AccumulateOutput->Code;
    ShaderSet.ResolvePixelBytecode    = ResolveOutput->Code;
    ShaderSet.VertexEntryPoint        = InProgram.EntryPoint;
    ShaderSet.AccumulateEntryPoint    = InProgram.EntryPoint;
    ShaderSet.ResolveEntryPoint       = InProgram.EntryPoint;
    ShaderSet.Format                  = VertexOutput->Format;
    ShaderSet.InlineConstantBytes     = AccumulateOutput->ResourceTable.InlineConstantBytes;
    ShaderSet.SceneBufferSlots        = ExtractSortedStorageSlots( *AccumulateOutput );
    ShaderSet.AccumulateTextureSlots =
        ExtractSortedTextureSlots<FRenderPathTracingShaderSet::AccumulateTextureCount>( *AccumulateOutput );
    ShaderSet.ResolveTextureSlots = ExtractSortedTextureSlots<FRenderPathTracingShaderSet::ResolveTextureCount>( *ResolveOutput );

    TVector<FString> Dependencies;
    AppendDependencies( Dependencies, VertexOutput->Dependencies );
    AppendDependencies( Dependencies, AccumulateOutput->Dependencies );
    AppendDependencies( Dependencies, ResolveOutput->Dependencies );

    const TSharedRef<const FRenderPathTracingShaderSet> SharedSet =
        MakeShared<const FRenderPathTracingShaderSet>( std::move( ShaderSet ) );
    State->PathTracingPrograms.insert_or_assign(
        InProgram.Name, FLoadedPathTracingShaderSet{ .ShaderSet = SharedSet, .Dependencies = std::move( Dependencies ) } );
    return FPathTracingShaderSetResult( TSharedPtr<const FRenderPathTracingShaderSet>( SharedSet ) );
}

/* */

Lumen::TOptional<Lumen::TSharedPtr<const Lumen::FRenderShaderSet>>
Lumen::FShaderProgramLoader::FindShaderSet ( const FStringView InProgramName ) const noexcept
{
    using FIterator          = TMap<FString, FLoadedShaderSet>::const_iterator;
    const FIterator Iterator = State->Programs.find( FString( InProgramName ) );
    if ( Iterator == State->Programs.end() )
    {
        return {};
    }
    return TOptional<TSharedPtr<const FRenderShaderSet>>( Iterator->second.ShaderSet );
}

/* */

Lumen::TOptional<Lumen::TSharedPtr<const Lumen::FRenderPathTracingShaderSet>>
Lumen::FShaderProgramLoader::FindPathTracingShaderSet ( const FStringView InProgramName ) const noexcept
{
    using FIterator          = TMap<FString, FLoadedPathTracingShaderSet>::const_iterator;
    const FIterator Iterator = State->PathTracingPrograms.find( FString( InProgramName ) );
    if ( Iterator == State->PathTracingPrograms.end() )
    {
        return {};
    }
    return TOptional<TSharedPtr<const FRenderPathTracingShaderSet>>( Iterator->second.ShaderSet );
}

/* */

Lumen::TOptional<Lumen::TVector<Lumen::FString>>
Lumen::FShaderProgramLoader::FindDependencies ( const FStringView InProgramName ) const noexcept
{
    using FForwardIterator                 = TMap<FString, FLoadedShaderSet>::const_iterator;
    const FForwardIterator ForwardIterator = State->Programs.find( FString( InProgramName ) );
    if ( ForwardIterator != State->Programs.end() )
    {
        return TOptional<TVector<FString>>( ForwardIterator->second.Dependencies );
    }

    using FPathTracingIterator                 = TMap<FString, FLoadedPathTracingShaderSet>::const_iterator;
    const FPathTracingIterator PathTracingIter = State->PathTracingPrograms.find( FString( InProgramName ) );
    if ( PathTracingIter != State->PathTracingPrograms.end() )
    {
        return TOptional<TVector<FString>>( PathTracingIter->second.Dependencies );
    }
    return {};
}

/* */

Lumen::FShaderCompileStats Lumen::FShaderProgramLoader::GetStats () const noexcept
{
    return State->Compiler->GetAggregateStats();
}

/**
 * Private
 */

Lumen::FShaderSetResult Lumen::FShaderProgramLoader::LoadProgram ( const FShaderProgramDesc &InProgram,
                                                                   const Bool bForwardPass ) noexcept
{
    if ( InProgram.Name.empty() ) [[unlikely]]
    {
        return MakeUnexpected( MakeShaderError( EShaderIssueCode::InvalidInput, "A shader program has no name." ) );
    }
    if ( InProgram.EntryPoint.empty() ) [[unlikely]]
    {
        return MakeUnexpected( MakeShaderError( EShaderIssueCode::InvalidInput, "A shader program has no entry point." ) );
    }
    if ( State->Programs.contains( InProgram.Name ) ) [[unlikely]]
    {
        return MakeUnexpected(
            MakeShaderError( EShaderIssueCode::InvalidInput, "Duplicate shader program name: ", InProgram.Name ) );
    }

    const FString VertexFileName = ProgramFileName( InProgram, InProgram.VertexSourceFile, ".vert" );
    const FString PixelFileName  = ProgramFileName( InProgram, InProgram.PixelSourceFile, ".frag" );

    LUMEN_OPTIONAL_AS( ResolvedVertex, ResolveProgramFile( *State, VertexFileName ),
                       MakeShaderError( EShaderIssueCode::SourceNotFound, "Shader source was not found: ", VertexFileName ) );
    LUMEN_OPTIONAL_AS( ResolvedPixel, ResolveProgramFile( *State, PixelFileName ),
                       MakeShaderError( EShaderIssueCode::SourceNotFound, "Shader source was not found: ", PixelFileName ) );

    LUMEN_EXPECT( Vertex, State->Compiler->Compile( MakeShaderCompileInput( InProgram, ResolvedVertex, ERenderShaderStage::Vertex,
                                                                            State->Environment, State->SearchRoots ) ) );
    LUMEN_EXPECT( Pixel, State->Compiler->Compile( MakeShaderCompileInput( InProgram, ResolvedPixel, ERenderShaderStage::Pixel,
                                                                           State->Environment, State->SearchRoots ) ) );

    UInt32 ConstantBytes = 0U;
    LUMEN_TRY( ReconcileProgramOutputs( *Vertex, *Pixel, ConstantBytes ) );

    if ( bForwardPass )
    {
        LUMEN_TRY( ValidateForwardShaderProgram( InProgram.Name, *Vertex, *Pixel ) );
    }

    FRenderShaderSet ShaderSet;
    ShaderSet.VertexBytecode      = Vertex->Code;
    ShaderSet.PixelBytecode       = Pixel->Code;
    ShaderSet.VertexEntryPoint    = InProgram.EntryPoint;
    ShaderSet.PixelEntryPoint     = InProgram.EntryPoint;
    ShaderSet.Format              = Vertex->Format;
    ShaderSet.InlineConstantBytes = ConstantBytes;

    TVector<FString> Dependencies;
    AppendDependencies( Dependencies, Vertex->Dependencies );
    AppendDependencies( Dependencies, Pixel->Dependencies );

    const TSharedRef<const FRenderShaderSet> SharedSet = MakeShared<const FRenderShaderSet>( std::move( ShaderSet ) );
    State->Programs.insert_or_assign( InProgram.Name,
                                      FLoadedShaderSet{ .ShaderSet = SharedSet, .Dependencies = std::move( Dependencies ) } );
    return FShaderSetResult( TSharedPtr<const FRenderShaderSet>( SharedSet ) );
}
