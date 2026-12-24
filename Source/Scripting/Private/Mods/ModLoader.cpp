/**
 * @file ModLoader.cpp
 * @brief Mods as live engine modules.
 */

#include <Mods/ModLoader.hpp>

#include <Algo/Find.hpp>
#include <Algo/ForEach.hpp>

#include <Logging/Logger.hpp>

#include <Meta/Reflection.hpp>

#include <Mods/ModDescriptorReader.hpp>
#include <Mods/ModScriptModule.hpp>

#include <format>

LUMEN_LOG_DEFINE_CATEGORY( LogModLoader, "Mods" );

/**
 * Private
 */

namespace
{

/** @brief Marks InOutMod `Failed` with InError, which comes back as the failure to report. */
Lumen::Scripting::FModFailure Fail ( Lumen::Scripting::FModEntry &InOutMod, Lumen::Script::FScriptError InError ) noexcept
{
    InOutMod.State   = Lumen::Scripting::EModState::Failed;
    InOutMod.Problem = InError.Message;
    InOutMod.Instance.Reset();
    return Lumen::Scripting::FModFailure{ .Name = InOutMod.Descriptor.Name, .Error = std::move( InError ) };
}

} // namespace

/**
 * Public
 */

Lumen::Scripting::FModLoader::FModLoader ( Runtime::FEngineBus &InBus,
                                           FModCatalog &InCatalog,
                                           const FScriptContextFactory &InContexts ) noexcept
    : Bus( InBus ), Catalog( InCatalog ), Contexts( InContexts )
{
    /* */
}

/* */

Lumen::TVector<Lumen::Scripting::FModFailure> Lumen::Scripting::FModLoader::Load ( const TSpan<const FString> InNames ) noexcept
{
    TVector<FModFailure> Failures;
    const TSpan<FModEntry> Mods = Catalog.GetMods();

    /** NOTE: Read again first: the order depends on the dependencies the files declare now. */
    TVector<Bool> Wanted( Mods.size(), false );
    for ( USize Index = 0ULL; Index < Mods.size(); ++Index )
    {
        FModEntry &Mod = Mods[Index];
        if ( Mod.IsRunning() or not ContainsModName( InNames, Mod.Descriptor.Name ) )
        {
            continue;
        }
        if ( Script::TScriptResult<void> Refreshed = Catalog.Refresh( Mod ); not Refreshed )
        {
            Failures.push_back( Fail( Mod, std::move( Refreshed ).Error() ) );
            continue;
        }
        Wanted[Index] = true;
    }

    const FModOrder Order = Catalog.ComputeOrder();
    for ( const UInt32 Index : Order.Order )
    {
        if ( not Wanted[Index] )
        {
            continue;
        }
        if ( Script::TScriptResult<void> Attached = Attach( Mods[Index] ); not Attached )
        {
            Failures.push_back( Fail( Mods[Index], std::move( Attached ).Error() ) );
        }
    }
    for ( USize Index = 0ULL; Index < Mods.size(); ++Index )
    {
        if ( Wanted[Index] and not Order.Refusal[Index].empty() )
        {
            Failures.push_back( Fail( Mods[Index], Script::FScriptError{ .Code    = Script::EScriptErrorCode::InvalidArguments,
                                                                         .Message = Order.Refusal[Index] } ) );
        }
    }
    return Failures;
}

/* */

void Lumen::Scripting::FModLoader::Unload ( const TSpan<const FString> InNames ) noexcept
{
    for ( USize Remaining = InNames.size(); Remaining > 0ULL; --Remaining )
    {
        if ( FModEntry *const Mod = Catalog.Find( InNames[Remaining - 1ULL] ) )
        {
            Detach( *Mod );
            Mod->Problem.clear();
        }
    }
}

/* */

void Lumen::Scripting::FModLoader::Report ( const FModFailure &InFailure ) noexcept
{
    if ( FModEntry *const Mod = Catalog.Find( InFailure.Name ) )
    {
        Mod->Problem = InFailure.Error.Message;
    }
    LUMEN_LOG_ERROR( LogModLoader, "Mod '{}': {}", InFailure.Name, InFailure.Error.Message );
    Bus.Publish( Topics::Scripting::ModFailed, InFailure );
}

/* */

void Lumen::Scripting::FModLoader::OnModuleAttached ( const FEngineModuleRef &InModule ) noexcept
{
    if ( FModEntry *const Mod = TakeAnswered( InModule.Name ) )
    {
        Mod->State = EModState::Loaded;
        LUMEN_LOG_DISPLAY( LogModLoader, "Mod '{}' loaded.", Mod->Descriptor.Name );
    }
}

/* */

void Lumen::Scripting::FModLoader::OnModuleDetached ( const FEngineModuleRef &InModule ) noexcept
{
    /**
     * INFO: A detach asked for here already moved the mod to Unloaded (or to Loading, for a reload); only a mod that left
     *       on its own is still Loaded.
     */
    FModEntry *const Mod = Catalog.FindByModule( InModule.Name );
    if ( Mod != nullptr and Mod->State == EModState::Loaded )
    {
        Mod->State = EModState::Unloaded;
        Mod->Instance.Reset();
        LUMEN_LOG_DISPLAY( LogModLoader, "Mod '{}' left.", Mod->Descriptor.Name );
    }
}

/* */

void Lumen::Scripting::FModLoader::OnModuleAttachFailed ( const FEngineModuleFailure &InFailure ) noexcept
{
    FModEntry *const Mod = TakeAnswered( InFailure.Name );
    if ( Mod == nullptr )
    {
        return;
    }

    /**
     * INFO: A mod that needs it cannot run without it: whatever was queued or started after it goes too. Reported once
     *       every state is settled, since an observer may call back.
     */
    const FString Name = Mod->Descriptor.Name;
    TVector<FModFailure> Failures;
    Failures.push_back( Fail(
        *Mod, Script::FScriptError{ .Code = Script::EScriptErrorCode::RuntimeError, .Message = InFailure.Error.Message } ) );

    const TVector<FString> Members = Catalog.CollectDependents( TSpan<const FString>( &Name, 1ULL ) );
    for ( USize Remaining = Members.size(); Remaining > 0ULL; --Remaining )
    {
        FModEntry *const Dependent = Catalog.Find( Members[Remaining - 1ULL] );
        if ( Dependent != nullptr and Dependent->IsRunning() )
        {
            Detach( *Dependent );
            Failures.push_back( Fail(
                *Dependent, Script::FScriptError{ .Code    = Script::EScriptErrorCode::RuntimeError,
                                                  .Message = std::format( "depends on '{}', which failed to load.", Name ) } ) );
        }
    }
    Algo::ForEach( Failures, [this] ( const FModFailure &InReported ) noexcept
    {
        Report( InReported );
    } );
}

/**
 * Private
 */

Lumen::Script::TScriptResult<void> Lumen::Scripting::FModLoader::Attach ( FModEntry &InOutMod ) noexcept
{
    const FModDescriptor &Descriptor = InOutMod.Descriptor;
    const FString *const Missing     = Algo::FindIf( Descriptor.Dependencies, [this] ( const FString &InNeeded ) noexcept -> Bool
    {
        const FModEntry *const Needed = Catalog.Find( InNeeded );
        return Needed == nullptr or not Needed->IsRunning();
    } );
    if ( Missing != nullptr )
    {
        return Script::MakeScriptFailure( Script::EScriptErrorCode::Unavailable,
                                          std::format( "depends on '{}', which is not loaded: load it first.", *Missing ) );
    }

    FScriptPermissions Permissions{ .Allow = Descriptor.Capabilities };
    Permissions.Allow.insert( Permissions.Allow.end(), InOutMod.SessionGrants.begin(), InOutMod.SessionGrants.end() );

    /** NOTE: The lines typed in an attached mod have its permissions, and must always be able to leave it. */
    Permissions.Allow.emplace_back( Topics::Mod::Detach.Name );

    const FString ModuleName = MakeModModuleName( Descriptor.Name );
    LUMEN_EXPECT( Plan, Contexts.Plan( Descriptor.Language, Descriptor.Name, { InOutMod.Directory.ToString() },
                                       MakeShared<FScriptApi>( Bus, ModuleName, std::move( Permissions ) ) ) );
    const TSharedRef<FModInstance> Instance = MakeShared<FModInstance>( Descriptor, InOutMod.Directory, std::move( Plan ) );

    const FEngineModuleFactory Factory{
        .Name   = ModuleName,
        .Create = [Instance, ModuleName] ( Runtime::FEngineBus &InBus ) noexcept -> TUniquePtr<Runtime::FEngineModule>
    {
        return MakeUnique<FModScriptModule>( InBus, ModuleName, Instance );
    } };
    const auto Reply = Bus.Request( Topics::Engine::AttachModule, Factory );
    if ( not Reply )
    {
        return Script::MakeScriptFailure(
            Script::EScriptErrorCode::Unavailable,
            std::format( "{} has no answer ({}).", Topics::Engine::AttachModule.Name, Meta::EnumName( Reply.Error() ) ) );
    }
    if ( not *Reply )
    {
        return Script::MakeScriptFailure( Script::EScriptErrorCode::Rejected, Reply->Error().Message );
    }

    InOutMod.Instance = Instance;
    InOutMod.PendingAttaches.push( Instance );
    InOutMod.State = EModState::Loading;
    InOutMod.Problem.clear();
    return {};
}

/* */

void Lumen::Scripting::FModLoader::Detach ( FModEntry &InOutMod ) noexcept
{
    if ( InOutMod.IsRunning() )
    {
        InOutMod.Instance->bCancelled = true;
        if ( not Bus.Send( Topics::Engine::DetachModule,
                           FEngineModuleRef{ .Name = MakeModModuleName( InOutMod.Descriptor.Name ) } ) )
        {
            LUMEN_LOG_WARNING( LogModLoader, "Mod '{}' cannot be detached: nothing listens to {}.", InOutMod.Descriptor.Name,
                               Topics::Engine::DetachModule.Name );
        }
    }
    InOutMod.Instance.Reset();
    InOutMod.State = EModState::Unloaded;
}

/* */

Lumen::Scripting::FModEntry *Lumen::Scripting::FModLoader::TakeAnswered ( const FStringView InModuleName ) noexcept
{
    FModEntry *const Mod = Catalog.FindByModule( InModuleName );
    if ( Mod == nullptr or Mod->PendingAttaches.empty() )
    {
        return nullptr;
    }
    const TSharedPtr<FModInstance> Answered = std::move( Mod->PendingAttaches.front() );
    Mod->PendingAttaches.pop();
    return Mod->State == EModState::Loading and Answered == Mod->Instance ? Mod : nullptr;
}
