/**
 * @file EngineShaderModule.cpp
 * @brief Manifest registration, scoped resolution and the engine shader loader owner.
 */

#include <Engine/Modules/EngineShaderModule.hpp>

#include <Algo/Any.hpp>
#include <Filesystem/Path.hpp>

#include <ShaderCompiler/ShaderProgramLoader.hpp>

#include <String/TextScanner.hpp>
#include <Templates/Optional.hpp>

/**
 * Private
 */

namespace
{

/** @brief Returns the process-wide bootstrap registry accumulated by generated manifest units. */
Lumen::TVector<Lumen::FShaderManifest> &ShaderManifestRegistry () noexcept
{
    static Lumen::TVector<Lumen::FShaderManifest> Registry;
    return Registry;
}

/* */

/** @brief Tests whether one manifest name part is a plain identifier (module or program scope). */
[[nodiscard]] Lumen::Bool IsValidNamePart ( const Lumen::FStringView InPart ) noexcept
{
    if ( InPart.empty() or not Lumen::IsAsciiIdentifierChar( InPart.front() ) )
    {
        return false;
    }
    return not Lumen::Algo::AnyOf( InPart, [] ( const Lumen::AnsiChar InCharacter ) noexcept -> Lumen::Bool
    {
        return not( Lumen::IsAsciiIdentifierChar( InCharacter ) or Lumen::IsDecimalDigit( InCharacter ) );
    } );
}

/* */

/** @brief Tests whether one manifest file is a non-empty relative path with the expected suffix. */
[[nodiscard]] Lumen::Bool IsRelativeShaderFile ( const Lumen::FStringView InFile, const Lumen::FStringView InSuffix ) noexcept
{
    return not InFile.empty() and InFile.front() != '/' and InFile.front() != '\\' and
           ( InFile.size() <= 1ULL or InFile[1ULL] != ':' ) and InFile.ends_with( InSuffix );
}

/* */

/** @brief Builds one scoped program name `<Owner>/<Name>`. */
[[nodiscard]] Lumen::FString ScopedManifestName ( const Lumen::FStringView InOwner, const Lumen::FStringView InName ) noexcept
{
    Lumen::FString Scoped = Lumen::FString( InOwner );
    Scoped += '/';
    Scoped += InName;
    return Scoped;
}

/* */

/**
 * @brief Returns the program InDesc describes, compiled by the first call and shared by the next ones.
 * @details The loader refuses to load a name twice, so a name it already holds is looked up instead.
 */
template <typename TShaderSet, typename TProgramDesc>
[[nodiscard]] Lumen::TExpected<Lumen::TSharedPtr<const TShaderSet>, Lumen::FShaderCompileError>
FindOrLoad ( const Lumen::TUniquePtr<Lumen::FShaderProgramLoader> &InLoader,
             Lumen::TOptional<Lumen::TSharedPtr<const TShaderSet>> ( Lumen::FShaderProgramLoader::*InFind )( Lumen::FStringView )
                 const noexcept,
             Lumen::TExpected<Lumen::TSharedPtr<const TShaderSet>, Lumen::FShaderCompileError> (
                 Lumen::FShaderProgramLoader::*InLoad )( const TProgramDesc & ) noexcept,
             const TProgramDesc &InDesc ) noexcept
{
    if ( not InLoader ) [[unlikely]]
    {
        return Lumen::MakeUnexpected( Lumen::MakeShaderError( Lumen::EShaderIssueCode::InternalFailure,
                                                              "The shader provider is not started: cannot load ", InDesc.Name ) );
    }
    if ( const Lumen::TOptional<Lumen::TSharedPtr<const TShaderSet>> Existing = ( InLoader.Get()->*InFind )( InDesc.Name ) )
    {
        return *Existing;
    }
    return ( InLoader.Get()->*InLoad )( InDesc );
}

/* */

/** @brief Builds one manifest registration failure. */
[[nodiscard]] Lumen::Runtime::FRuntimeError ManifestFailure ( Lumen::FString InMessage ) noexcept
{
    return Lumen::Runtime::RuntimeFailure( Lumen::Runtime::ERuntimeStage::PreInit,
                                           Lumen::Runtime::ERuntimeErrorCode::InvalidState, std::move( InMessage ) )
        .Error();
}

} // namespace

/**
 * Public
 */

void Lumen::RegisterShaderManifest ( FShaderManifest InManifest ) noexcept
{
    ShaderManifestRegistry().push_back( std::move( InManifest ) );
}

/* */

const Lumen::TVector<Lumen::FShaderManifest> &Lumen::GetShaderManifests () noexcept
{
    return ShaderManifestRegistry();
}

/* */

void Lumen::ClearShaderManifests () noexcept
{
    ShaderManifestRegistry().clear();
}

/* */

Lumen::FShaderManifestRegistrar::FShaderManifestRegistrar ( FShaderManifest InManifest ) noexcept
{
    RegisterShaderManifest( std::move( InManifest ) );
}

/* */

Lumen::TOptional<Lumen::FString> Lumen::Runtime::ResolveShaderProgramName ( const FStringView InCaller,
                                                                            const FStringView InLogicalName ) noexcept
{
    if ( InLogicalName.contains( '/' ) )
    {
        return TOptional<FString>( FString( InLogicalName ) );
    }
    return InCaller.empty() ? TOptional<FString>{} : TOptional<FString>( ScopedManifestName( InCaller, InLogicalName ) );
}

/* */

Lumen::Runtime::FEngineShaderModule::FEngineShaderModule ( FEngineBus &InBus, FConfig InConfig ) noexcept
    : FEngineModule( InBus, "Shader" ), Config( std::move( InConfig ) )
{
    /* */
}

/* */

Lumen::Runtime::FEngineShaderModule::~FEngineShaderModule () noexcept
{
    OnStop();
}

/* */

Lumen::Runtime::TRuntimeResult<void> Lumen::Runtime::FEngineShaderModule::AddManifest ( FShaderManifest InManifest ) noexcept
{
    TVector<FString> PendingKeys;
    LUMEN_TRY( ValidateManifest( InManifest, PendingKeys ) );

    for ( FShaderManifestEntry &Entry : InManifest.Entries )
    {
        Entries.insert_or_assign( ScopedManifestName( InManifest.OwnerModule, Entry.Name ), std::move( Entry ) );
    }
    return {};
}

/* */

Lumen::Runtime::TRuntimeResult<void>
Lumen::Runtime::FEngineShaderModule::AddManifests ( const TVector<FShaderManifest> &InManifests ) noexcept
{
    /**
     * INFO: One pending-key domain spans the whole batch, so duplicates across manifests are
     *       caught before anything is inserted; a rejected batch registers nothing.
     */

    TVector<FString> PendingKeys;
    for ( const FShaderManifest &Manifest : InManifests )
    {
        LUMEN_TRY( ValidateManifest( Manifest, PendingKeys ) );
    }

    for ( const FShaderManifest &Manifest : InManifests )
    {
        for ( const FShaderManifestEntry &Entry : Manifest.Entries )
        {
            Entries.insert_or_assign( ScopedManifestName( Manifest.OwnerModule, Entry.Name ), Entry );
        }
    }
    return {};
}

/* */

Lumen::Runtime::TRuntimeResult<void> Lumen::Runtime::FEngineShaderModule::OnStartImpl () noexcept
{
    /**
     * INFO: Roots default to the executable directory, which holds the engine shaders, then to
     *       the resources of this game; the working directory is never a fallback, so a launch
     *       from any directory resolves the same files.
     */

    FShaderProgramLoaderConfig LoaderConfig;
    LoaderConfig.Compiler.FileSystem = Config.FileSystem;
    LoaderConfig.SearchRoots         = Config.SearchRoots;

    if ( LoaderConfig.SearchRoots.empty() )
    {
        const TOptional<Filesystem::FPath> ExecutableDirectory = Filesystem::GetExecutableDirectory();
        const TOptional<Filesystem::FPath> ResourceDirectory   = Filesystem::GetExecutableResourceDirectory();
        if ( not ExecutableDirectory or not ResourceDirectory ) [[unlikely]]
        {
            return MakeUnexpected(
                ManifestFailure( "Shader provider cannot locate the executable directory holding shader resources." ) );
        }

        LoaderConfig.SearchRoots = { ExecutableDirectory->ToString(), ResourceDirectory->ToString() };
    }

    /**
     * INFO: The provider knows no individual shader file: programs and their includes
     *       resolve generically through the loader's search roots/environment, and a
     *       missing file surfaces at Load through the loader's structured errors.
     */
    Loader = MakeUnique<FShaderProgramLoader>( std::move( LoaderConfig ) );
    Respond( Topics::Shader::Load, this, &FEngineShaderModule::OnLoad );
    return {};
}

/* */

void Lumen::Runtime::FEngineShaderModule::OnStopImpl () noexcept
{
    Loader.Reset();
}

/* */

Lumen::FRasterShaderSetResult Lumen::Runtime::FEngineShaderModule::GetRasterShaderSet () noexcept
{
    return FindOrLoad( Loader, &FShaderProgramLoader::FindRasterShaderSet, &FShaderProgramLoader::LoadRasterShaderSet,
                       FRasterProgramDesc{} );
}

/* */

Lumen::FPathTracingShaderSetResult Lumen::Runtime::FEngineShaderModule::GetPathTracingShaderSet () noexcept
{
    return FindOrLoad( Loader, &FShaderProgramLoader::FindPathTracingShaderSet, &FShaderProgramLoader::LoadPathTracingShaderSet,
                       FPathTracingProgramDesc{} );
}

/**
 * Private
 */

Lumen::Runtime::TRuntimeResult<void>
Lumen::Runtime::FEngineShaderModule::ValidateManifest ( const FShaderManifest &InManifest,
                                                        TVector<FString> &InOutPendingKeys ) const noexcept
{
    if ( not IsValidNamePart( InManifest.OwnerModule ) ) [[unlikely]]
    {
        return MakeUnexpected( ManifestFailure( "Shader manifest owner must be a plain module name." ) );
    }
    if ( InManifest.Entries.empty() ) [[unlikely]]
    {
        FString Message = std::format( "Shader manifest for module '{}' declares no entries.", InManifest.OwnerModule );
        return MakeUnexpected( ManifestFailure( std::move( Message ) ) );
    }

    /**
     * INFO: Validate every entry (and its scoped key) before inserting any, so a rejected
     *       manifest never leaves a half-registered module behind.
     */

    for ( const FShaderManifestEntry &Entry : InManifest.Entries )
    {
        if ( not IsValidNamePart( Entry.Name ) ) [[unlikely]]
        {
            FString Message =
                std::format( "Shader manifest entry name must be a plain program name; module '{}'.", InManifest.OwnerModule );
            return MakeUnexpected( ManifestFailure( std::move( Message ) ) );
        }
        if ( not IsRelativeShaderFile( Entry.VertexFile, ".vert" ) or not IsRelativeShaderFile( Entry.PixelFile, ".frag" ) )
            [[unlikely]]
        {
            FString Message = std::format( "Shader program '{}' must name relative .vert/.frag files.",
                                           ScopedManifestName( InManifest.OwnerModule, Entry.Name ) );
            return MakeUnexpected( ManifestFailure( std::move( Message ) ) );
        }

        const Lumen::FString ScopedName = ScopedManifestName( InManifest.OwnerModule, Entry.Name );
        const Lumen::Bool bDuplicate =
            Entries.contains( ScopedName ) or
            Lumen::Algo::AnyOf( InOutPendingKeys, [&ScopedName] ( const Lumen::FString &InExisting ) noexcept -> Lumen::Bool
        {
            return InExisting == ScopedName;
        } );
        if ( bDuplicate ) [[unlikely]]
        {
            FString Message = std::format( "Duplicate shader program registration: {}", ScopedName );
            return MakeUnexpected( ManifestFailure( std::move( Message ) ) );
        }
        InOutPendingKeys.push_back( ScopedName );
    }
    return {};
}

/* */

Lumen::FLoadShaderResult Lumen::Runtime::FEngineShaderModule::OnLoad ( const FBusRequestContext &InContext,
                                                                       const FString &InLogicalName ) noexcept
{
    if ( InLogicalName.empty() ) [[unlikely]]
    {
        return MakeUnexpected( MakeShaderError( EShaderIssueCode::InvalidInput, "Shader.Load must name a program." ) );
    }

    const TOptional<FString> ScopedName = ResolveShaderProgramName( InContext.Caller, InLogicalName );
    if ( not ScopedName ) [[unlikely]]
    {
        return MakeUnexpected(
            MakeShaderError( EShaderIssueCode::InvalidInput,
                             "Shader.Load requires a caller context or a qualified program name: ", InLogicalName ) );
    }

    const auto Entry = Entries.find( *ScopedName );
    if ( Entry == Entries.end() ) [[unlikely]]
    {
        return MakeUnexpected(
            MakeShaderError( EShaderIssueCode::SourceNotFound, "No shader manifest entry for program: ", *ScopedName ) );
    }

    FShaderProgramDesc Desc;
    Desc.Name             = *ScopedName;
    Desc.VertexSourceFile = Entry->second.VertexFile;
    Desc.PixelSourceFile  = Entry->second.PixelFile;
    return FindOrLoad( Loader, &FShaderProgramLoader::FindShaderSet, &FShaderProgramLoader::LoadForwardPassShaderSet, Desc );
}
