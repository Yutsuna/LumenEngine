/**
 * @file ShaderProgramLoader.cpp
 * @brief Implements the declarative shader program loader.
 */

#include <Algo/Any.hpp>
#include <Algo/Sort.hpp>
#include <Filesystem/FilesystemUtils.hpp>
#include <Filesystem/Path.hpp>
#include <Meta/Reflection.hpp>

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

/** @brief Compile settings shared by every directory scanned program description. */
template <typename TProgramDesc>
[[nodiscard]] Lumen::FShaderProgramDesc MakeProgramDesc ( const TProgramDesc &InProgram ) noexcept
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

[[nodiscard]] Lumen::FShaderProgramDesc
MakePathTracingProgramDesc ( [[maybe_unused]] const Lumen::FShaderProgramLoaderState &InState,
                             const Lumen::FPathTracingProgramDesc &InProgram ) noexcept
{
    Lumen::FShaderProgramDesc ProgramDesc = MakeProgramDesc( InProgram );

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

/** @brief Checks what every load request must hold before anything is compiled. */
[[nodiscard]] Lumen::FShaderCompileStatus ValidateRequest ( const Lumen::FStringView InKind,
                                                            const Lumen::FStringView InName,
                                                            const Lumen::FStringView InEntryPoint,
                                                            const Lumen::Bool bInAlreadyLoaded ) noexcept
{
    Lumen::FStringView Violation;
    if ( InName.empty() )
    {
        Violation = " has no name.";
    }
    else if ( InEntryPoint.empty() )
    {
        Violation = " has no entry point.";
    }
    else if ( bInAlreadyLoaded )
    {
        Violation = " is already loaded under this name.";
    }
    if ( Violation.empty() )
    {
        return {};
    }

    Lumen::FString Message( InKind );
    if ( not InName.empty() )
    {
        Message += " '";
        Message += InName;
        Message += '\'';
    }
    Message += Violation;
    return Lumen::MakeUnexpected( Lumen::MakeShaderError( Lumen::EShaderIssueCode::InvalidInput, Message ) );
}

/* */

/** @brief Registers InShaderSet under InName and returns the shared set. */
template <typename TShaderSet>
[[nodiscard]] Lumen::TSharedPtr<const TShaderSet>
RegisterShaderSet ( Lumen::TMap<Lumen::FString, Lumen::TLoadedShaderSet<TShaderSet>> &InOutRegistry,
                    const Lumen::FString &InName,
                    TShaderSet InShaderSet,
                    Lumen::TVector<Lumen::FString> InDependencies ) noexcept
{
    const Lumen::TSharedRef<const TShaderSet> SharedSet = Lumen::MakeShared<const TShaderSet>( std::move( InShaderSet ) );
    InOutRegistry.insert_or_assign(
        InName, Lumen::TLoadedShaderSet<TShaderSet>{ .ShaderSet = SharedSet, .Dependencies = std::move( InDependencies ) } );
    return Lumen::TSharedPtr<const TShaderSet>( SharedSet );
}

/* */

template <typename TShaderSet>
[[nodiscard]] Lumen::TOptional<Lumen::TSharedPtr<const TShaderSet>>
FindSet ( const Lumen::TMap<Lumen::FString, Lumen::TLoadedShaderSet<TShaderSet>> &InRegistry,
          const Lumen::FStringView InName ) noexcept
{
    const auto Iterator = InRegistry.find( Lumen::FString( InName ) );
    if ( Iterator == InRegistry.end() )
    {
        return {};
    }
    return Lumen::TOptional<Lumen::TSharedPtr<const TShaderSet>>( Iterator->second.ShaderSet );
}

/* */

template <typename TShaderSet>
[[nodiscard]] Lumen::TOptional<Lumen::TVector<Lumen::FString>>
FindSetDependencies ( const Lumen::TMap<Lumen::FString, Lumen::TLoadedShaderSet<TShaderSet>> &InRegistry,
                      const Lumen::FStringView InName ) noexcept
{
    const auto Iterator = InRegistry.find( Lumen::FString( InName ) );
    if ( Iterator == InRegistry.end() )
    {
        return {};
    }
    return Lumen::TOptional<Lumen::TVector<Lumen::FString>>( Iterator->second.Dependencies );
}

/* */

/**
 * @brief Reconciles one vertex/pixel pair into a renderer shader set and appends its sources to InOutDependencies.
 */
[[nodiscard]] Lumen::TExpected<Lumen::FRenderShaderSet, Lumen::FShaderCompileError>
MakeGraphicsShaderSet ( const Lumen::FStringView InEntryPoint,
                        const Lumen::FShaderCompileOutput &InVertex,
                        const Lumen::FShaderCompileOutput &InPixel,
                        Lumen::TVector<Lumen::FString> &InOutDependencies ) noexcept
{
    Lumen::UInt32 ConstantBytes = 0U;
    LUMEN_TRY( Lumen::ReconcileProgramOutputs( InVertex, InPixel, ConstantBytes ) );

    Lumen::FRenderShaderSet ShaderSet;
    ShaderSet.VertexBytecode      = InVertex.Code;
    ShaderSet.PixelBytecode       = InPixel.Code;
    ShaderSet.VertexEntryPoint    = Lumen::FString( InEntryPoint );
    ShaderSet.PixelEntryPoint     = Lumen::FString( InEntryPoint );
    ShaderSet.Format              = InVertex.Format;
    ShaderSet.InlineConstantBytes = ConstantBytes;

    AppendDependencies( InOutDependencies, InVertex.Dependencies );
    AppendDependencies( InOutDependencies, InPixel.Dependencies );
    return ShaderSet;
}

/* */

/**
 * @brief Reconciles (and, for a forward pass, validates) one vertex/pixel pair, registers the resulting set under
 *        InProgram.Name and returns it.
 */
[[nodiscard]] Lumen::FShaderSetResult RegisterGraphicsSet ( Lumen::FShaderProgramLoaderState &InOutState,
                                                            const Lumen::FShaderProgramDesc &InProgram,
                                                            const Lumen::FShaderCompileOutput &InVertex,
                                                            const Lumen::FShaderCompileOutput &InPixel,
                                                            const Lumen::Bool bInForwardPass ) noexcept
{
    Lumen::TVector<Lumen::FString> Dependencies;
    LUMEN_EXPECT( ShaderSet, MakeGraphicsShaderSet( InProgram.EntryPoint, InVertex, InPixel, Dependencies ) );
    if ( bInForwardPass )
    {
        LUMEN_TRY( Lumen::ValidateForwardShaderProgram( InProgram.Name, InVertex, InPixel ) );
    }
    return Lumen::FShaderSetResult(
        RegisterShaderSet( InOutState.Programs, InProgram.Name, std::move( ShaderSet ), std::move( Dependencies ) ) );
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

/**
 * @brief Role of a program declared by name: the enumerator of TRole spelled InName, Count excluded.
 */
template <typename TRole> [[nodiscard]] Lumen::TOptional<TRole> FindShaderRole ( const Lumen::FStringView InName ) noexcept
{
    Lumen::TOptional<TRole> Found;
    Lumen::Meta::ForEachEnumerator<TRole>( [&Found, InName] ( const Lumen::FStringView InRoleName, const TRole InRole ) noexcept
    {
        if ( InRole != TRole::Count and InRoleName == InName )
        {
            Found = Lumen::TOptional<TRole>( InRole );
        }
    } );
    return Found;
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
            Role, FindShaderRole<Lumen::EPathTracingKernel>( Compute->KernelName ),
            Lumen::MakeShaderError( Lumen::EShaderIssueCode::InvalidInput,
                                    "A path tracing compute stage declares no known kernel: ", Compute->KernelName ) );
        const Lumen::USize Kernel = static_cast<Lumen::USize>( Role );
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

/* */

using FRasterStages = Lumen::TArray<Lumen::FRasterProgramStages, Lumen::FRenderRasterShaderSet::ProgramCount>;

/**
 * @brief Gives the stages of one compiled stage kind to every raster program they declare.
 */
[[nodiscard]] Lumen::FShaderCompileStatus
AssignRasterStageKind ( const Lumen::TVector<Lumen::FShaderCompileOutputRef> &InStages,
                        const Lumen::FStringView InKind,
                        Lumen::FShaderCompileOutputRef Lumen::FRasterProgramStages::*InSlot,
                        FRasterStages &InOutPrograms ) noexcept
{
    for ( const Lumen::FShaderCompileOutputRef &Stage : InStages )
    {
        if ( Stage->ProgramNames.empty() ) [[unlikely]]
        {
            Lumen::FString Message = "A raster ";
            Message += InKind;
            Message += " stage declares no program; it needs a `#pragma lumen_program <Name>` line.";
            return Lumen::MakeUnexpected( Lumen::MakeShaderError( Lumen::EShaderIssueCode::InvalidInput, Message ) );
        }
        for ( const Lumen::FString &ProgramName : Stage->ProgramNames )
        {
            LUMEN_OPTIONAL_AS( Program, FindShaderRole<Lumen::ERenderRasterProgram>( ProgramName ),
                               Lumen::MakeShaderError( Lumen::EShaderIssueCode::InvalidInput,
                                                       "A raster stage declares no known program: ", ProgramName ) );
            Lumen::FShaderCompileOutputRef &Slot = InOutPrograms[static_cast<Lumen::USize>( Program )].*InSlot;
            if ( Slot ) [[unlikely]]
            {
                Lumen::FString Message = "Two raster ";
                Message += InKind;
                Message += " stages declare the program: ";
                return Lumen::MakeUnexpected(
                    Lumen::MakeShaderError( Lumen::EShaderIssueCode::InvalidInput, Message, ProgramName ) );
            }
            Slot = Stage;
        }
    }
    return {};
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
    LUMEN_TRY(
        ValidateRequest( "Shader program", InProgram.Name, InProgram.EntryPoint, State->Programs.contains( InProgram.Name ) ) );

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

Lumen::FRasterShaderSetResult Lumen::FShaderProgramLoader::LoadRasterShaderSet ( const FRasterProgramDesc &InProgram ) noexcept
{
    LUMEN_TRY( ValidateRequest( "Raster program", InProgram.Name, InProgram.EntryPoint,
                                State->RasterPrograms.contains( InProgram.Name ) ) );

    LUMEN_EXPECT( StageFiles, CollectStageFiles( *State, {}, InProgram.ProgramsDirectory ) );
    LUMEN_EXPECT( Stages, CompileStages( *State, MakeProgramDesc( InProgram ), InProgram.InlineBlockName, StageFiles ) );
    if ( not Stages.Compute.empty() ) [[unlikely]]
    {
        return MakeUnexpected(
            MakeShaderError( EShaderIssueCode::InvalidInput,
                             "A raster shader set holds no compute stage; found one in: ", InProgram.ProgramsDirectory ) );
    }

    FRasterStages Programs{};
    LUMEN_TRY( AssignRasterStageKind( Stages.Vertex, "vertex", &FRasterProgramStages::Vertex, Programs ) );
    LUMEN_TRY( AssignRasterStageKind( Stages.Pixel, "pixel", &FRasterProgramStages::Pixel, Programs ) );

    FRenderRasterShaderSet ShaderSet;
    TVector<FString> Dependencies;
    for ( USize Index = 0ULL; Index < Programs.size(); ++Index )
    {
        LUMEN_TRY( ValidateRasterShaderProgram( InProgram, static_cast<ERenderRasterProgram>( Index ), Programs[Index] ) );
        LUMEN_EXPECT( Program, MakeGraphicsShaderSet( InProgram.EntryPoint, *Programs[Index].Vertex, *Programs[Index].Pixel,
                                                      Dependencies ) );
        ShaderSet.Programs[Index] = std::move( Program );
    }

    return FRasterShaderSetResult(
        RegisterShaderSet( State->RasterPrograms, InProgram.Name, std::move( ShaderSet ), std::move( Dependencies ) ) );
}

/* */

Lumen::FPathTracingShaderSetResult
Lumen::FShaderProgramLoader::LoadPathTracingShaderSet ( const FPathTracingProgramDesc &InProgram ) noexcept
{
    LUMEN_TRY( ValidateRequest( "Path tracing program", InProgram.Name, InProgram.EntryPoint,
                                State->PathTracingPrograms.contains( InProgram.Name ) ) );

    LUMEN_EXPECT( StageFiles, CollectStageFiles( *State, InProgram.StageFiles, InProgram.ProgramsDirectory ) );
    LUMEN_EXPECT(
        Stages, CompileStages( *State, MakePathTracingProgramDesc( *State, InProgram ), InProgram.InlineBlockName, StageFiles ) );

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

    return FPathTracingShaderSetResult(
        RegisterShaderSet( State->PathTracingPrograms, InProgram.Name, std::move( ShaderSet ), std::move( Dependencies ) ) );
}

/* */

Lumen::TOptional<Lumen::TSharedPtr<const Lumen::FRenderShaderSet>>
Lumen::FShaderProgramLoader::FindShaderSet ( const FStringView InProgramName ) const noexcept
{
    return FindSet( State->Programs, InProgramName );
}

/* */

Lumen::TOptional<Lumen::TSharedPtr<const Lumen::FRenderRasterShaderSet>>
Lumen::FShaderProgramLoader::FindRasterShaderSet ( const FStringView InProgramName ) const noexcept
{
    return FindSet( State->RasterPrograms, InProgramName );
}

/* */

Lumen::TOptional<Lumen::TSharedPtr<const Lumen::FRenderPathTracingShaderSet>>
Lumen::FShaderProgramLoader::FindPathTracingShaderSet ( const FStringView InProgramName ) const noexcept
{
    return FindSet( State->PathTracingPrograms, InProgramName );
}

/* */

Lumen::TOptional<Lumen::TVector<Lumen::FString>>
Lumen::FShaderProgramLoader::FindDependencies ( const FStringView InProgramName ) const noexcept
{
    if ( TOptional<TVector<FString>> Forward = FindSetDependencies( State->Programs, InProgramName ) )
    {
        return Forward;
    }
    if ( TOptional<TVector<FString>> Raster = FindSetDependencies( State->RasterPrograms, InProgramName ) )
    {
        return Raster;
    }
    return FindSetDependencies( State->PathTracingPrograms, InProgramName );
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
    LUMEN_TRY(
        ValidateRequest( "Shader program", InProgram.Name, InProgram.EntryPoint, State->Programs.contains( InProgram.Name ) ) );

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
