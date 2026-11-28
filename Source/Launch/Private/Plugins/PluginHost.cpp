/**
 * @file PluginHost.cpp
 * @brief Plugin ABI validation, stable descriptor copies and quiescent unload.
 */

#include <Plugins/PluginHost.hpp>

#include <Algo/ForEach.hpp>
#include <Logging/Logger.hpp>
#include <Templates/Expected.hpp>

#include <utility>

/**
 * Private
 */

namespace
{

LUMEN_LOG_DEFINE_CATEGORY( LogPluginHost, "PluginHost" );

}

struct Lumen::Launch::FPluginHost::FDescriptorStorage
{
    FModuleDescriptor Descriptor;
    TVector<FServiceProvider> Provides;
    TVector<FModuleDep> Requires;
    TVector<FModuleDep> OptionalRequires;
    TVector<FModuleDep> MultipleRequires;
    TVector<FModuleDep> Before;
    TVector<FStringView> CliOptions;
};

struct Lumen::Launch::FPluginHost::FPluginRecord
{
    HAL::FPlatformDynamicLibrary Library;
    FStringView Name;
    TVector<TUniquePtr<FDescriptorStorage>> Descriptors;
};

/**
 * Public
 */

Lumen::Launch::FPluginHost::FPluginHost ( FModuleManager &InModules ) noexcept : Modules( InModules )
{
    /* */
}

Lumen::Launch::FPluginHost::~FPluginHost () noexcept
{
    Shutdown();
    /** INFO: A failed shutdown deliberately leaks the native handles rather than unloading live plugin code. */
    for ( TUniquePtr<FPluginRecord> &Plugin : Plugins )
    {
        static_cast<void>( Plugin.Release() );
    }
    Plugins.clear();
}

Lumen::TUnexpected<Lumen::Launch::FLaunchError> Lumen::Launch::FPluginHost::Failure ( const ELaunchErrorCode InCode,
                                                                                      const FStringView InMessage ) noexcept
{
    return LaunchFailure( ELaunchStage::Init, InCode, Strings.Intern( InMessage ) );
}

Lumen::FStringView Lumen::Launch::FPluginHost::Intern ( const AnsiChar *const InText ) noexcept
{
    return InText != nullptr ? Strings.Intern( InText ) : FStringView{};
}

Lumen::TVector<Lumen::Launch::FModuleDep>
Lumen::Launch::FPluginHost::CopyDependencies ( const TSpan<const FModuleDep> InSource ) noexcept
{
    TVector<FModuleDep> Result;
    Result.reserve( InSource.size() );

    Algo::ForEach( InSource, [&] ( const FModuleDep &Dependency )
    {
        Result.push_back( { .Id            = Dependency.Id,
                            .Name          = Strings.Intern( Dependency.Name ),
                            .QualifiedName = Strings.Intern( Dependency.QualifiedName ) } );
    } );
    return Result;
}

Lumen::Launch::TLaunchResult<Lumen::TUniquePtr<Lumen::Launch::FPluginHost::FDescriptorStorage>>
Lumen::Launch::FPluginHost::CopyDescriptor ( const FModuleDescriptor &InSource ) noexcept
{
    TUniquePtr<FDescriptorStorage> Storage = MakeUnique<FDescriptorStorage>();
    Storage->Descriptor                    = InSource;
    Storage->Descriptor.Name               = Strings.Intern( InSource.Name );
    Storage->Descriptor.QualifiedName      = Strings.Intern( InSource.QualifiedName );
    Storage->Descriptor.Next               = nullptr;
    Storage->Descriptor.bRegistered        = false;

    Storage->Provides.reserve( InSource.Provides.size() );
    for ( const FServiceProvider &Provider : InSource.Provides )
    {
        if ( Provider.Upcast == nullptr )
        {
            return Failure( ELaunchErrorCode::InvalidConfiguration, "Plugin provider has no upcast entry point" );
        }

        Storage->Provides.push_back( { .Id               = Provider.Id,
                                       .Name             = Strings.Intern( Provider.Name ),
                                       .QualifiedName    = Strings.Intern( Provider.QualifiedName ),
                                       .Upcast           = Provider.Upcast,
                                       .InterfaceVersion = Provider.InterfaceVersion } );
        for ( const FModuleDescriptor *Current = GetRegisteredModuleHead(); Current != nullptr; Current = Current->Next )
        {

            for ( const FServiceProvider &Existing : Current->Provides )
            {
                if ( Existing.Id == Provider.Id and Existing.InterfaceVersion != Provider.InterfaceVersion )
                {
                    return Failure( ELaunchErrorCode::InvalidConfiguration, "Plugin service interface version mismatch" );
                }
            }
        }
    }

    Storage->Requires         = CopyDependencies( InSource.Requires );
    Storage->OptionalRequires = CopyDependencies( InSource.OptionalRequires );
    Storage->MultipleRequires = CopyDependencies( InSource.MultipleRequires );
    Storage->Before           = CopyDependencies( InSource.Before );
    Storage->CliOptions.reserve( InSource.CliOptions.size() );

    Algo::ForEach( InSource.CliOptions, [&] ( const FStringView Option )
    {
        Storage->CliOptions.push_back( Strings.Intern( Option ) );
    } );

    Storage->Descriptor.Provides         = Storage->Provides;
    Storage->Descriptor.Requires         = Storage->Requires;
    Storage->Descriptor.OptionalRequires = Storage->OptionalRequires;
    Storage->Descriptor.MultipleRequires = Storage->MultipleRequires;
    Storage->Descriptor.Before           = Storage->Before;
    Storage->Descriptor.CliOptions       = Storage->CliOptions;
    return Storage;
}

Lumen::Launch::TLaunchResult<void> Lumen::Launch::FPluginHost::Load ( const FStringView InPath ) noexcept
{

    /**
     * Failed to load the plugin
     */
    auto Loaded = HAL::FPlatformDynamicLibrary::Load( InPath );
    if ( not Loaded )
    {
        return Failure( ELaunchErrorCode::ModuleCreationFailed, Loaded.Error().Message );
    }

    /**
     * Failed to get the plugin manifest symbol
     */
    auto Symbol = Loaded->GetSymbol( PluginManifestSymbol );
    if ( not Symbol )
    {
        return Failure( ELaunchErrorCode::ModuleCreationFailed, Symbol.Error().Message );
    }

    /**
     * Failed to get the plugin manifest
     */
    const auto GetManifest                = reinterpret_cast<FGetPluginManifest>( *Symbol );
    const FPluginManifest *const Manifest = GetManifest();
    if ( Manifest == nullptr or Manifest->StructSize < sizeof( FPluginManifest ) or Manifest->AbiVersion != PluginAbiVersion or
         Manifest->Name == nullptr or ( Manifest->DescriptorCount != 0U and Manifest->Descriptors == nullptr ) )
    {
        return Failure( ELaunchErrorCode::InvalidConfiguration, "Invalid or incompatible plugin manifest" );
    }

    /**
     * Pluging already loaded
     */
    const FStringView Name = Intern( Manifest->Name );
    if ( IsLoaded( Name ) )
    {
        return Failure( ELaunchErrorCode::ConflictingModule, "Plugin is already loaded" );
    }

    TUniquePtr<FPluginRecord> Plugin = MakeUnique<FPluginRecord>();
    Plugin->Library                  = std::move( *Loaded );
    Plugin->Name                     = Name;
    Plugin->Descriptors.reserve( Manifest->DescriptorCount );

    for ( UInt32 Index = 0U; Index < Manifest->DescriptorCount; ++Index )
    {

        const FPluginDescriptor &Entry = Manifest->Descriptors[Index];
        if ( Entry.StructSize < sizeof( FPluginDescriptor ) or Entry.ModuleDescriptor == nullptr )
        {
            return Failure( ELaunchErrorCode::InvalidConfiguration, "Invalid plugin module descriptor" );
        }

        const auto *const Source = static_cast<const FModuleDescriptor *>( Entry.ModuleDescriptor );
        LUMEN_EXPECT( Copied, CopyDescriptor( *Source ) );

        if ( Modules.GetStatus( Copied->Descriptor.Id ) )
        {
            return Failure( ELaunchErrorCode::ConflictingModule, "Plugin module identifier is already registered" );
        }

        Plugin->Descriptors.push_back( std::move( Copied ) );
    }

    FPluginRecord *const Record = Plugin.Get();
    Plugins.push_back( std::move( Plugin ) );

    Algo::ForEach( Record->Descriptors, [&] ( const TUniquePtr<FDescriptorStorage> &Storage )
    {
        RegisterModuleDescriptor( Storage->Descriptor );
        Modules.RequestLoad( Storage->Descriptor );
    } );

    LUMEN_TRY_EXPECT_ERROR( Modules.Reconcile() );

    for ( const TUniquePtr<FDescriptorStorage> &Storage : Record->Descriptors )
    {
        const auto Status = Modules.GetStatus( Storage->Descriptor.Id );
        if ( not Status or Status->State != EModuleState::Live )
        {

            const FStringView Diagnostic = Status ? Strings.Intern( Status->Diagnostic ) : "Plugin module did not start";
            Algo::ForEach( Record->Descriptors, [&] ( const TUniquePtr<FDescriptorStorage> &Entry )
            {
                Modules.RequestUnload( Entry->Descriptor.Id );
            } );

            static_cast<void>( Modules.Reconcile() );
            static_cast<void>( Unload( Name ) );
            return Failure( ELaunchErrorCode::ModuleCreationFailed, Diagnostic );
        }
    }
    return {};
}

Lumen::Launch::TLaunchResult<void> Lumen::Launch::FPluginHost::Unload ( const FStringView InName ) noexcept
{
    FPluginRecord *Record = nullptr;
    USize RecordIndex     = 0ULL;

    for ( USize Index = 0ULL; Index < Plugins.size(); ++Index )
    {
        if ( Plugins[Index]->Name == InName )
        {
            Record      = Plugins[Index].Get();
            RecordIndex = Index;
            break;
        }
    }

    if ( Record == nullptr )
    {
        return Failure( ELaunchErrorCode::MissingDependency, "Plugin is not loaded" );
    }

    for ( const TUniquePtr<FDescriptorStorage> &Storage : Record->Descriptors )
    {
        const auto Status = Modules.GetStatus( Storage->Descriptor.Id );
        if ( Status and Status->State == EModuleState::Live )
        {
            return Failure( ELaunchErrorCode::InvalidConfiguration, "Plugin still owns live modules; unload was refused" );
        }
    }

    Algo::ForEach( Record->Descriptors, [&] ( const TUniquePtr<FDescriptorStorage> &Storage )
    {
        Modules.RequestUnload( Storage->Descriptor.Id );
    } );

    LUMEN_TRY_EXPECT_ERROR( Modules.Reconcile() );

    for ( const TUniquePtr<FDescriptorStorage> &Storage : Record->Descriptors )
    {
        if ( not Modules.UnregisterDescriptor( Storage->Descriptor ) )
        {
            return Failure( ELaunchErrorCode::InvalidConfiguration, "Plugin module is not quiescent" );
        }
        UnregisterModuleDescriptor( Storage->Descriptor );
    }
    Record->Library.Unload();
    Plugins.erase( Plugins.begin() + static_cast<ISize>( RecordIndex ) );
    return {};
}

void Lumen::Launch::FPluginHost::Shutdown () noexcept
{
    for ( const TUniquePtr<FPluginRecord> &Plugin : Plugins )
    {
        Algo::ForEach( Plugin->Descriptors, [&] ( const TUniquePtr<FDescriptorStorage> &Storage )
        {
            Modules.RequestUnload( Storage->Descriptor.Id );
        } );
    }

    if ( not Modules.Reconcile() )
    {
        LUMEN_LOG_WARNING( LogPluginHost, "Plugin shutdown reconciliation failed" );
        return;
    }

    while ( not Plugins.empty() )
    {
        const FStringView Name = Plugins.back()->Name;

        if ( not Unload( Name ) )
        {
            LUMEN_LOG_WARNING( LogPluginHost, "Plugin '{}' could not be quiesced during shutdown.", Name );
            return;
        }
    }
}

Lumen::Bool Lumen::Launch::FPluginHost::IsLoaded ( const FStringView InName ) const noexcept
{
    return Algo::AnyOf( Plugins, [&] ( const TUniquePtr<FPluginRecord> &Plugin )
    {
        return Plugin->Name == InName;
    } );
}

Lumen::USize Lumen::Launch::FPluginHost::Num () const noexcept
{
    return Plugins.size();
}
