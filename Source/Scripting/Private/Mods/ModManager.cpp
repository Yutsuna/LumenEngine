/**
 * @file ModManager.cpp
 * @brief The mod system.
 */

#include <Mods/ModManager.hpp>

#include <Algo/ForEach.hpp>

#include <Filesystem/Path.hpp>

#include <Logging/Logger.hpp>

#include <Mods/ModDescriptorReader.hpp>
#include <Mods/ModTemplate.hpp>

#include <String/StringUtils.hpp>

#include <format>

LUMEN_LOG_DEFINE_CATEGORY( LogModManager, "Mods" );

/**
 * Private
 */

namespace
{

/** @brief Failures as the one error a console command answers. */
Lumen::Script::TScriptResult<void> ToResult ( const Lumen::TVector<Lumen::Scripting::FModFailure> &InFailures ) noexcept
{
    if ( InFailures.empty() )
    {
        return {};
    }
    return Lumen::Script::MakeScriptFailure( InFailures.front().Error.Code,
                                             Lumen::JoinStrings( InFailures, "\n",
                                                                 [] ( const Lumen::Scripting::FModFailure &InFailure ) noexcept
    {
        return std::format( "{}: {}", InFailure.Name, InFailure.Error.Message );
    } ) );
}

/* */

Lumen::Scripting::FModInfo MakeModInfo ( const Lumen::Scripting::FModEntry &InMod ) noexcept
{
    Lumen::Scripting::FModInfo Info{
        .Name        = InMod.Descriptor.Name,
        .Version     = InMod.Descriptor.Version,
        .Language    = InMod.Descriptor.Language,
        .Directory   = InMod.Directory.ToString(),
        .State       = InMod.State,
        .Problem     = InMod.Problem,
        .Permissions = InMod.Descriptor.Capabilities,
    };
    Info.Permissions.insert( Info.Permissions.end(), InMod.SessionGrants.begin(), InMod.SessionGrants.end() );
    return Info;
}

} // namespace

/**
 * Public
 */

Lumen::Scripting::FModManager::FModManager ( Runtime::FEngineBus &InBus,
                                             Filesystem::IFileSystem &InFileSystem,
                                             const FScriptContextFactory &InContexts,
                                             FModManagerSettings InSettings ) noexcept
    : FileSystem( InFileSystem ), Settings( std::move( InSettings ) ), Catalog( InFileSystem, Settings.ModRoots ),
      Loader( InBus, Catalog, InContexts ), Watcher( InFileSystem, Settings.PollSeconds ), Attachment( InBus, Catalog ),
      bLoadPending( Settings.bLoadOnStart )
{
    /* */
}

/* */

Lumen::Scripting::FModCatalog &Lumen::Scripting::FModManager::GetCatalog () noexcept
{
    return Catalog;
}

/* */

Lumen::Scripting::FModLoader &Lumen::Scripting::FModManager::GetLoader () noexcept
{
    return Loader;
}

/* */

Lumen::Scripting::FModAttachment &Lumen::Scripting::FModManager::GetAttachment () noexcept
{
    return Attachment;
}

/* */

void Lumen::Scripting::FModManager::OnFrameUpdate ( const Runtime::FBusFrameTick &InTick ) noexcept
{
    if ( bLoadPending )
    {
        bLoadPending = false;
        LoadInstalled();
        return;
    }
    UpdateMods( InTick.DeltaSeconds );
    ReloadChanged( InTick.DeltaSeconds );
}

/* */

void Lumen::Scripting::FModManager::Shutdown () noexcept
{
    Catalog.Clear();
    bLoadPending = false;
}

/* */

Lumen::Scripting::FModList Lumen::Scripting::FModManager::List () const noexcept
{
    FModList Reply;
    Algo::ForEach( Catalog.GetMods(), [&Reply] ( const FModEntry &InMod ) noexcept
    {
        Reply.Mods.push_back( MakeModInfo( InMod ) );
    } );
    Algo::ForEach( Catalog.GetIssues(), [&Reply] ( const FModDiscoveryIssue &InIssue ) noexcept
    {
        Reply.Issues.push_back( FModIssue{ .Directory = InIssue.Directory, .Message = InIssue.Message } );
    } );
    return Reply;
}

/* */

Lumen::Script::TScriptResult<Lumen::Scripting::FModOperation>
Lumen::Scripting::FModManager::Load ( const FStringView InName ) noexcept
{
    LUMEN_EXPECT( Mod, Catalog.Require( InName ) );
    const FString Name = Mod->Descriptor.Name;
    if ( not Mod->IsRunning() )
    {
        LUMEN_TRY( ToResult( LoadAndWatch( TSpan<const FString>( &Name, 1ULL ) ) ) );
    }
    return FModOperation{ .Names = { Name } };
}

/* */

Lumen::Script::TScriptResult<Lumen::Scripting::FModOperation>
Lumen::Scripting::FModManager::Unload ( const FStringView InName ) noexcept
{
    LUMEN_EXPECT( Mod, Catalog.Require( InName ) );
    const FString Name = Mod->Descriptor.Name;

    /** NOTE: A mod needs the mods it depends on: unloading one unloads its dependents. */
    const TVector<FString> Members = Catalog.CollectDependents( TSpan<const FString>( &Name, 1ULL ) );
    Loader.Unload( Members );
    Attachment.OnUnloaded( Members );
    Algo::ForEach( Members, [this] ( const FString &InMember ) noexcept
    {
        Watcher.Unwatch( InMember );
    } );
    return FModOperation{ .Names = Members };
}

/* */

Lumen::Script::TScriptResult<Lumen::Scripting::FModOperation>
Lumen::Scripting::FModManager::Reload ( const FStringView InName ) noexcept
{
    LUMEN_EXPECT( Mod, Catalog.Require( InName ) );
    const FString Name = Mod->Descriptor.Name;

    const TVector<FString> Members = Catalog.CollectDependents( TSpan<const FString>( &Name, 1ULL ) );
    Loader.Unload( Members );
    LUMEN_TRY( ToResult( LoadAndWatch( Members ) ) );
    return FModOperation{ .Names = Members };
}

/* */

Lumen::Script::TScriptResult<Lumen::Scripting::FModOperation>
Lumen::Scripting::FModManager::New ( const FStringView InName, const FStringView InLanguage ) noexcept
{
    if ( not IsValidModName( InName ) )
    {
        return Script::MakeScriptFailure( Script::EScriptErrorCode::InvalidArguments,
                                          std::format( "'{}' is not a mod name: use letters, digits, '_' and '-'.", InName ) );
    }
    if ( Settings.ModRoots.empty() )
    {
        return Script::MakeScriptFailure( Script::EScriptErrorCode::Unavailable, "no mod root is configured." );
    }
    if ( Catalog.Find( InName ) != nullptr )
    {
        return Script::MakeScriptFailure( Script::EScriptErrorCode::Collision,
                                          std::format( "a mod named '{}' is already installed.", InName ) );
    }

    const Filesystem::FPath Target = Filesystem::FPath( Settings.ModRoots.front() ) / InName;
    LUMEN_TRY( CreateModFromTemplate( FileSystem, Filesystem::FPath( Settings.TemplateDirectory ), Target, InName, InLanguage ) );
    Catalog.Discover();

    /** NOTE: The mod exists even when its first load fails. */
    return Load( InName );
}

/* */

Lumen::Script::TScriptResult<Lumen::Scripting::FModDirectory>
Lumen::Scripting::FModManager::GetDirectory ( const FStringView InName ) noexcept
{
    LUMEN_EXPECT( Mod, Catalog.Require( InName ) );
    return FModDirectory{ .Path = Mod->Directory.ToString() };
}

/* */

Lumen::Script::TScriptResult<void> Lumen::Scripting::FModManager::Grant ( const FStringView InName,
                                                                          const FStringView InPattern ) noexcept
{
    LUMEN_EXPECT( Mod, Catalog.Require( InName ) );
    if ( InPattern.empty() )
    {
        return Script::MakeScriptFailure( Script::EScriptErrorCode::InvalidArguments,
                                          "a permission pattern is needed, like World.*." );
    }

    Mod->SessionGrants.emplace_back( InPattern );
    if ( Mod->Instance )
    {
        Mod->Instance->Plan.Api->Grant( FString( InPattern ) );
    }
    return {};
}

/**
 * Private
 */

Lumen::TVector<Lumen::Scripting::FModFailure>
Lumen::Scripting::FModManager::LoadAndWatch ( const TSpan<const FString> InNames ) noexcept
{
    if ( Settings.bHotReload )
    {
        Algo::ForEach( InNames, [this] ( const FString &InName ) noexcept
        {
            if ( const FModEntry *const Mod = Catalog.Find( InName ) )
            {
                Watcher.Watch( InName, Mod->Directory );
            }
        } );
    }
    return Loader.Load( InNames );
}

/* */

void Lumen::Scripting::FModManager::LoadAndReport ( const TSpan<const FString> InNames ) noexcept
{
    Algo::ForEach( LoadAndWatch( InNames ), [this] ( const FModFailure &InFailure ) noexcept
    {
        Loader.Report( InFailure );
    } );
}

/* */

void Lumen::Scripting::FModManager::LoadInstalled () noexcept
{
    TVector<FString> Names;
    Algo::ForEach( Catalog.GetMods(), [&Names] ( const FModEntry &InMod ) noexcept
    {
        Names.push_back( InMod.Descriptor.Name );
    } );
    if ( not Names.empty() )
    {
        LUMEN_LOG_DISPLAY( LogModManager, "Loading {} mod(s).", Names.size() );
        LoadAndReport( Names );
    }
}

/* */

void Lumen::Scripting::FModManager::UpdateMods ( const Float64 InDeltaSeconds ) noexcept
{
    /**
     * INFO: One frame subscription for every mod: bus topics hold a fixed number of subscribers, and the number of mods is
     *       the user's. A hook may create a mod, which grows the catalog: the live instances are collected first.
     */
    TVector<TSharedPtr<FModInstance>> Instances;
    Algo::ForEach( Catalog.GetMods(), [&Instances] ( const FModEntry &InMod ) noexcept
    {
        if ( InMod.State == EModState::Loaded and InMod.Instance )
        {
            Instances.push_back( InMod.Instance );
        }
    } );

    const Script::FValue DeltaTime = Script::FValue::MakeFloat( InDeltaSeconds );
    for ( const TSharedPtr<FModInstance> &Instance : Instances )
    {
        if ( Instance->bUpdateDisabled or not Instance->Context or not Instance->Context->HasHook( "OnUpdate" ) )
        {
            continue;
        }
        if ( auto Updated = Instance->Context->CallHook( "OnUpdate", TSpan<const Script::FValue>( &DeltaTime, 1ULL ) );
             not Updated )
        {
            /** NOTE: Once, not every frame: a failing update would otherwise flood the log and the console. */
            Instance->bUpdateDisabled = true;
            Loader.Report( FModFailure{ .Name = Instance->Descriptor.Name, .Error = std::move( Updated ).Error() } );
        }
    }
}

/* */

void Lumen::Scripting::FModManager::ReloadChanged ( const Float64 InDeltaSeconds ) noexcept
{
    TVector<FString> Changed;
    Algo::ForEach( Watcher.Tick( InDeltaSeconds ), [this, &Changed] ( const FString &InName ) noexcept
    {
        if ( const FModEntry *const Mod = Catalog.Find( InName ); Mod != nullptr and Mod->Descriptor.bHotReload )
        {
            Changed.push_back( InName );
        }
    } );
    if ( Changed.empty() )
    {
        return;
    }

    const TVector<FString> Members = Catalog.CollectDependents( Changed );
    LUMEN_LOG_DISPLAY( LogModManager, "Files changed: reloading {} mod(s).", Members.size() );
    Loader.Unload( Members );
    LoadAndReport( Members );
}
