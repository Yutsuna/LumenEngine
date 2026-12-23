/**
 * @file ShaderProgramLoader.cpp
 * @brief Implements the declarative shader program loader.
 */

#include <Algo/Any.hpp>
#include <Algo/Sort.hpp>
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
    if ( InState.CompilerConfig.GetFileSystem().DirectoryExists( DirectPath ) )
    {
        return Lumen::TOptional<Lumen::Filesystem::FPath>( DirectPath );
    }
    for ( const Lumen::FString &Root : InState.SearchRoots )
    {
        const Lumen::Filesystem::FPath Candidate = Lumen::Filesystem::FPath( Root ) / InDirectory;
        if ( InState.CompilerConfig.GetFileSystem().DirectoryExists( Candidate ) )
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
    if ( InPath.ends_with( ".comp" ) )
    {
        return Lumen::TOptional<Lumen::ERenderShaderStage>( Lumen::ERenderShaderStage::Compute );
    }
    return {};
}

/* */

[[nodiscard]] Lumen::TExpected<Lumen::TVector<Lumen::FString>, Lumen::FShaderCompileError>
CollectStageFiles ( const Lumen::FShaderProgramLoaderState &InState,
                    const Lumen::TVector<Lumen::FString> &InStageFiles,
                    const Lumen::FStringView InProgramsDirectory ) noexcept
{
    if ( not InStageFiles.empty() )
    {
        Lumen::TVector<Lumen::FString> ResolvedFiles;
        ResolvedFiles.reserve( InStageFiles.size() );
        for ( const Lumen::FString &StageFile : InStageFiles )
        {
            LUMEN_OPTIONAL_AS(
                Resolved, ResolveProgramFile( InState, StageFile ),
                Lumen::MakeShaderError( Lumen::EShaderIssueCode::SourceNotFound, "Shader stage was not found: ", StageFile ) );
            ResolvedFiles.push_back( Resolved );
        }
        return ResolvedFiles;
    }

    LUMEN_OPTIONAL_AS( ResolvedDir, ResolveProgramDirectory( InState, InProgramsDirectory ),
                       Lumen::MakeShaderError( Lumen::EShaderIssueCode::SourceNotFound,
                                               "Shader directory was not found: ", Lumen::FString( InProgramsDirectory ) ) );

    Lumen::TVector<Lumen::FString> Discovered;
    const Lumen::TExpected<void, Lumen::Filesystem::EFileError> Listed = InState.CompilerConfig.GetFileSystem().ForEachEntry(
        ResolvedDir, false,
        [&Discovered] ( const Lumen::Filesystem::FPath &InEntryPath, const Lumen::Bool bInIsDirectory ) noexcept -> Lumen::Bool
    {
        if ( not bInIsDirectory and InferStageFromPath( InEntryPath.ToString() ).HasValue() )
        {
            Discovered.push_back( InEntryPath.ToString() );
        }
        return true;
    } );
    if ( not Listed ) [[unlikely]]
    {
        return Lumen::MakeUnexpected( Lumen::MakeShaderError(
            Lumen::EShaderIssueCode::SourceNotFound, "Failed to enumerate shader directory: ", ResolvedDir.ToString() ) );
    }

    Lumen::Algo::Sort( Discovered );
    return Discovered;
}

/* */

/**
 * @struct FCompiledStages
 * @brief Compiled stages of one directory scan, in discovery order.
 */
struct FCompiledStages final
{
    Lumen::TVector<Lumen::FShaderCompileOutputRef> Vertex;
    Lumen::TVector<Lumen::FShaderCompileOutputRef> Pixel;
    Lumen::TVector<Lumen::FShaderCompileOutputRef> Compute;
};

/**
 * @brief Compiles every vertex, pixel and compute stage file of a program; other files are ignored.
 */
[[nodiscard]] Lumen::TExpected<FCompiledStages, Lumen::FShaderCompileError>
CompileStages ( Lumen::FShaderProgramLoaderState &InOutState,
                const Lumen::FShaderProgramDesc &InProgram,
                const Lumen::FStringView InInlineBlockName,
                const Lumen::TVector<Lumen::FString> &InStageFiles ) noexcept
{
    FCompiledStages Stages;
    for ( const Lumen::FString &StageFile : InStageFiles )
    {
        const Lumen::TOptional<Lumen::ERenderShaderStage> Stage = InferStageFromPath( StageFile );
        if ( not Stage )
        {
            continue;
        }

        LUMEN_EXPECT( Compiled,
                      InOutState.Compiler->Compile( Lumen::MakeShaderCompileInput(
                          InProgram, StageFile, *Stage, InOutState.Environment, InOutState.SearchRoots, InInlineBlockName ) ) );
        if ( Compiled->Stage == Lumen::ERenderShaderStage::Vertex )
        {
            Stages.Vertex.push_back( Compiled );
        }
        else if ( Compiled->Stage == Lumen::ERenderShaderStage::Pixel )
        {
            Stages.Pixel.push_back( Compiled );
        }
        else if ( Compiled->Stage == Lumen::ERenderShaderStage::Compute )
        {
            Stages.Compute.push_back( Compiled );
        }
    }
    return Stages;
}

/* */

[[nodiscard]] Lumen::FShaderProgramDesc MakeProgramDesc ( const Lumen::FDirectoryProgramDesc &InProgram ) noexcept
{
    Lumen::FShaderProgramDesc ProgramDesc;
    ProgramDesc.Name               = InProgram.Name;
    ProgramDesc.EntryPoint         = InProgram.EntryPoint;
    ProgramDesc.IncludeDirectories = InProgram.IncludeDirectories;
    ProgramDesc.Defines            = InProgram.Defines;
    ProgramDesc.VirtualIncludes    = InProgram.VirtualIncludes;
    return ProgramDesc;
}

/* */

[[nodiscard]] Lumen::FShaderProgramDesc MakeProgramDesc ( [[maybe_unused]] const Lumen::FShaderProgramLoaderState &InState,
                                                          const Lumen::FPathTracingProgramDesc &InProgram ) noexcept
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

    return ProgramDesc;
}

/* */

/**
 * @brief Reconciles (and, for a forward pass, validates) one vertex/pixel pair, registers the resulting set under InProgram.Name
 * and returns it.
 */
[[nodiscard]] Lumen::FShaderSetResult RegisterGraphicsSet ( Lumen::FShaderProgramLoaderState &InOutState,
                                                            const Lumen::FShaderProgramDesc &InProgram,
                                                            const Lumen::FShaderCompileOutput &InVertex,
                                                            const Lumen::FShaderCompileOutput &InPixel,
                                                            const Lumen::Bool bInForwardPass ) noexcept
{
    Lumen::UInt32 ConstantBytes = 0U;
    LUMEN_TRY( Lumen::ReconcileProgramOutputs( InVertex, InPixel, ConstantBytes ) );
    if ( bInForwardPass )
    {
        LUMEN_TRY( Lumen::ValidateForwardShaderProgram( InProgram.Name, InVertex, InPixel ) );
    }

    Lumen::FRenderShaderSet ShaderSet;
    ShaderSet.VertexBytecode      = InVertex.Code;
    ShaderSet.PixelBytecode       = InPixel.Code;
    ShaderSet.VertexEntryPoint    = InProgram.EntryPoint;
    ShaderSet.PixelEntryPoint     = InProgram.EntryPoint;
    ShaderSet.Format              = InVertex.Format;
    ShaderSet.InlineConstantBytes = ConstantBytes;

    Lumen::TVector<Lumen::FString> Dependencies;
    AppendDependencies( Dependencies, InVertex.Dependencies );
    AppendDependencies( Dependencies, InPixel.Dependencies );

    const Lumen::TSharedRef<const Lumen::FRenderShaderSet> SharedSet =
        Lumen::MakeShared<const Lumen::FRenderShaderSet>( std::move( ShaderSet ) );
    InOutState.Programs.insert_or_assign(
        InProgram.Name, Lumen::FLoadedShaderSet{ .ShaderSet = SharedSet, .Dependencies = std::move( Dependencies ) } );
    return Lumen::FShaderSetResult( Lumen::TSharedPtr<const Lumen::FRenderShaderSet>( SharedSet ) );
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

/** @brief Kernel a compute stage declares by name; empty when the path tracer has no such kernel. */
[[nodiscard]] Lumen::TOptional<Lumen::USize> FindPathTracingKernel ( const Lumen::FStringView InKernelName ) noexcept
{
    constexpr Lumen::TArray<Lumen::FStringView, Lumen::FRenderPathTracingShaderSet::KernelCount> KernelNames = {
        "CloudNoise", "Reproject", "Trace", "FineWavelet", "CoarseWavelet", "Compose",
    };
    for ( Lumen::USize Index = 0ULL; Index < KernelNames.size(); ++Index )
    {
        if ( KernelNames[Index] == InKernelName )
        {
            return Lumen::TOptional<Lumen::USize>( Index );
        }
    }
    return {};
}

/* */

/**
 * @brief Gives each compiled stage its role in the path tracing program.
 * @details A compute stage names its kernel itself; its file name means nothing here.
 */
[[nodiscard]] Lumen::TExpected<Lumen::FPathTracingStages, Lumen::FShaderCompileError>
AssignPathTracingStages ( const FCompiledStages &InStages ) noexcept
{
    if ( InStages.Vertex.size() != 1ULL or InStages.Pixel.size() != 1ULL or
         InStages.Compute.size() != Lumen::FRenderPathTracingShaderSet::KernelCount ) [[unlikely]]
    {
        Lumen::FString Message = "Path tracing shader set requires exactly one vertex stage, one pixel stage and ";
        Message += Lumen::ToString( static_cast<Lumen::UInt64>( Lumen::FRenderPathTracingShaderSet::KernelCount ) );
        Message += " compute kernels; found ";
        Message += Lumen::ToString( static_cast<Lumen::UInt64>( InStages.Vertex.size() ) );
        Message += " vertex, ";
        Message += Lumen::ToString( static_cast<Lumen::UInt64>( InStages.Pixel.size() ) );
        Message += " pixel and ";
        Message += Lumen::ToString( static_cast<Lumen::UInt64>( InStages.Compute.size() ) );
        Message += " compute. Files an older build left in the program directory count too.";
        return Lumen::MakeUnexpected( Lumen::MakeShaderError( Lumen::EShaderIssueCode::InvalidInput, Message ) );
    }

    Lumen::FPathTracingStages Assigned;
    Assigned.Vertex       = InStages.Vertex.front();
    Assigned.PresentPixel = InStages.Pixel.front();
    for ( const Lumen::FShaderCompileOutputRef &Compute : InStages.Compute )
    {
        LUMEN_OPTIONAL_AS(
            Kernel, FindPathTracingKernel( Compute->KernelName ),
            Lumen::MakeShaderError( Lumen::EShaderIssueCode::InvalidInput,
                                    "A path tracing compute stage declares no known kernel: ", Compute->KernelName ) );
        if ( Assigned.Kernels[Kernel] ) [[unlikely]]
        {
            return Lumen::MakeUnexpected(
                Lumen::MakeShaderError( Lumen::EShaderIssueCode::InvalidInput,
                                        "Two path tracing compute stages declare the kernel: ", Compute->KernelName ) );
        }
        Assigned.Kernels[Kernel] = Compute;
    }
    return Assigned;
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

Lumen::FShaderSetResult Lumen::FShaderProgramLoader::LoadDirectoryProgram ( const FDirectoryProgramDesc &InProgram ) noexcept
{
    if ( InProgram.Name.empty() ) [[unlikely]]
    {
        return MakeUnexpected( MakeShaderError( EShaderIssueCode::InvalidInput, "A directory shader program has no name." ) );
    }
    if ( InProgram.EntryPoint.empty() ) [[unlikely]]
    {
        return MakeUnexpected(
            MakeShaderError( EShaderIssueCode::InvalidInput, "A directory shader program has no entry point." ) );
    }
    if ( State->Programs.contains( InProgram.Name ) ) [[unlikely]]
    {
        return MakeUnexpected(
            MakeShaderError( EShaderIssueCode::InvalidInput, "Duplicate shader program name: ", InProgram.Name ) );
    }

    const FShaderProgramDesc ProgramDesc = MakeProgramDesc( InProgram );
    LUMEN_EXPECT( StageFiles, CollectStageFiles( *State, {}, InProgram.ProgramsDirectory ) );
    LUMEN_EXPECT( Stages, CompileStages( *State, ProgramDesc, InProgram.InlineBlockName, StageFiles ) );

    if ( Stages.Vertex.size() != 1ULL or Stages.Pixel.size() != 1ULL ) [[unlikely]]
    {
        FString Message = "Shader program '";
        Message += InProgram.Name;
        Message += "' requires exactly one vertex and one pixel stage in '";
        Message += InProgram.ProgramsDirectory;
        Message += "'; found ";
        Message += ToString( static_cast<UInt64>( Stages.Vertex.size() ) );
        Message += " vertex and ";
        Message += ToString( static_cast<UInt64>( Stages.Pixel.size() ) );
        Message += " pixel.";
        return MakeUnexpected( MakeShaderError( EShaderIssueCode::InvalidInput, Message ) );
    }

    const FShaderCompileOutput &Vertex = *Stages.Vertex.front();
    const FShaderCompileOutput &Pixel  = *Stages.Pixel.front();
    LUMEN_TRY( ValidateDirectoryShaderProgram( InProgram, Vertex, Pixel ) );
    return RegisterGraphicsSet( *State, ProgramDesc, Vertex, Pixel, false );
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

    LUMEN_EXPECT( StageFiles, CollectStageFiles( *State, InProgram.StageFiles, InProgram.ProgramsDirectory ) );
    LUMEN_EXPECT( Stages, CompileStages( *State, MakeProgramDesc( *State, InProgram ), InProgram.InlineBlockName, StageFiles ) );

    LUMEN_EXPECT( Assigned, AssignPathTracingStages( Stages ) );
    LUMEN_TRY( ValidatePathTracingShaderProgram( InProgram.Name, InProgram, Assigned ) );

    const FShaderCompileOutput &Trace = *Assigned.Kernels[static_cast<USize>( EPathTracingKernel::Trace )];

    FRenderPathTracingShaderSet ShaderSet;
    ShaderSet.VertexBytecode       = Assigned.Vertex->Code;
    ShaderSet.PresentPixelBytecode = Assigned.PresentPixel->Code;
    ShaderSet.EntryPoint           = InProgram.EntryPoint;
    ShaderSet.Format               = Assigned.Vertex->Format;
    ShaderSet.InlineConstantBytes  = Trace.ResourceTable.InlineConstantBytes;
    ShaderSet.SceneBufferSlots     = ExtractSortedStorageSlots( Trace );

    TVector<FString> Dependencies;
    AppendDependencies( Dependencies, Assigned.Vertex->Dependencies );
    AppendDependencies( Dependencies, Assigned.PresentPixel->Dependencies );
    for ( USize Index = 0ULL; Index < Assigned.Kernels.size(); ++Index )
    {
        ShaderSet.KernelBytecode[Index] = Assigned.Kernels[Index]->Code;
        AppendDependencies( Dependencies, Assigned.Kernels[Index]->Dependencies );
    }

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

    return RegisterGraphicsSet( *State, InProgram, *Vertex, *Pixel, bForwardPass );
}
