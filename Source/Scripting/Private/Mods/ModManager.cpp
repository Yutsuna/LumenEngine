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

/** @brief `Rainbow`, or `Rainbow and its dependents: Sky, Sea`. */
Lumen::FString NameWithDependents ( const Lumen::FStringView InName, const Lumen::TVector<Lumen::FString> &InMembers ) noexcept
{
    Lumen::FString Dependents;
    Lumen::Algo::ForEach( InMembers, [&Dependents, InName] ( const Lumen::FString &InMember ) noexcept
    {
        if ( not Lumen::EqualsIgnoreCase( InMember, InName ) )
        {
            Lumen::AppendSeparated( Dependents, InMember, ", " );
        }
    } );
    return Dependents.empty() ? Lumen::FString( InName ) : std::format( "{} and its dependents: {}", InName, Dependents );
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

Lumen::Script::TScriptResult<Lumen::FString> Lumen::Scripting::FModManager::Load ( const FStringView InName ) noexcept
{
    LUMEN_EXPECT( Mod, Catalog.Require( InName ) );
    const FString Name = Mod->Descriptor.Name;
    if ( Mod->IsRunning() )
    {
        return FString( std::format( "{} is already loaded.", Name ) );
    }

    LUMEN_TRY( ToResult( LoadAndWatch( TSpan<const FString>( &Name, 1ULL ) ) ) );
    return FString( std::format( "Loading {}: it starts at the next frame.", Name ) );
}

/* */

Lumen::Script::TScriptResult<Lumen::FString> Lumen::Scripting::FModManager::Unload ( const FStringView InName ) noexcept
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
    return FString( std::format( "Unloaded {}.", NameWithDependents( Name, Members ) ) );
}

/* */

Lumen::Script::TScriptResult<Lumen::FString> Lumen::Scripting::FModManager::Reload ( const FStringView InName ) noexcept
{
    LUMEN_EXPECT( Mod, Catalog.Require( InName ) );
    const FString Name = Mod->Descriptor.Name;

    const TVector<FString> Members = Catalog.CollectDependents( TSpan<const FString>( &Name, 1ULL ) );
    Loader.Unload( Members );
    LUMEN_TRY( ToResult( LoadAndWatch( Members ) ) );
    return FString( std::format( "Reloading {}.", NameWithDependents( Name, Members ) ) );
}

/* */

Lumen::Script::TScriptResult<Lumen::FString> Lumen::Scripting::FModManager::New ( const FStringView InName,
                                                                                  const FStringView InLanguage ) noexcept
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

    /** NOTE: The mod exists from here on: a load that fails is told, it does not undo the creation. */
    const Script::TScriptResult<FString> Loaded = Load( InName );
    return FString( std::format( "Created {} in {}. {}", InName, Target,
                                 Loaded ? *Loaded : std::format( "Not loaded: {}", Loaded.Error().Message ) ) );
}

/* */

Lumen::Script::TScriptResult<Lumen::FString> Lumen::Scripting::FModManager::Grant ( const FStringView InName,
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
    return FString( std::format( "{} may now use {} until the engine stops.", Mod->Descriptor.Name, InPattern ) );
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
