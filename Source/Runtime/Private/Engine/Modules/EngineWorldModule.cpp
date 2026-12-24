/**
 * @file EngineWorldModule.cpp
 * @brief World creation, stable scheduling, logical closure and deferred storage drain.
 */

#include <Engine/Modules/EngineWorldLease.hpp>
#include <Engine/Modules/EngineWorldModule.hpp>

#include <Actor/StaticActor.hpp>

#include <Algo/Find.hpp>
#include <Algo/ForEach.hpp>

#include <Logging/Logger.hpp>
#include <Meta/Reflection.hpp>
#include <String/StringUtils.hpp>

LUMEN_LOG_DEFINE_CATEGORY( LogRuntimeWorld, "RuntimeWorld" );

/**
 * Private
 */

namespace
{

/**
 * INFO: Latest-event cache capacity derived from the world's simultaneous-actor bound:
 *       clamped so tiny worlds still cache useful projections and huge defaults stay bounded.
 */
inline Lumen::USize ActorEventCacheCapacity ( const Lumen::USize InMaxActors ) noexcept
{
    return InMaxActors < 64ULL ? 64ULL : ( InMaxActors > 4096ULL ? 4096ULL : InMaxActors );
}

/* */

/**
 * INFO: Unregisters one world's event cache and purges its relays together; used by both
 *       stop loops and by RetireWorld so the pair can never drift apart.
 */
void RetireWorldCaches ( Lumen::Runtime::FEngineBus *const Bus, const Lumen::Runtime::Internal::FWorldLease &InLease ) noexcept
{
    const Lumen::UInt64 WorldId = InLease.World.GetWorldId();
    Bus->UnregisterActorEventCache( WorldId );
    Bus->PurgeRelaysForWorld( WorldId );
}

} // namespace

/**
 * Public
 */

Lumen::Runtime::Internal::FWorldLease::FWorldLease ( const FWorldDesc &InDesc,
                                                     TSharedRef<FActorTypeCatalog> InActorTypes ) noexcept
    : ActorTypes( std::move( InActorTypes ) ), World( InDesc ), TickFailurePolicy( InDesc.TickFailurePolicy )
{
    Journal.Reserve( FWorldIngressJournal::DefaultCapacity );
    World.SetIngressJournal( &Journal );
}

/* */

void Lumen::Runtime::Internal::FWorldLease::RequestClose () noexcept
{
    /**
     * INFO: The flag is published before the clear so a racing attachment rechecks it and backs out;
     *       logical closure then releases every retained attachment handle immediately.
     */
    bCloseRequested.store( true, std::memory_order_release );

    const HAL::TUniqueLock<HAL::FPlatformMutex> Lock( Mutex );
    MeshAttachments.clear();
    PendingDestroys.clear();
}

/* */

Lumen::Bool Lumen::Runtime::Internal::FWorldLease::IsCloseRequested () const noexcept
{
    return bCloseRequested.load( std::memory_order_acquire );
}

/* */

void Lumen::Runtime::Internal::FWorldLease::RetireDeadActors () noexcept
{
    /**
     * INFO: Refused rollback destroys are replayed first so their actors (and handles) retire in this
     *       same purge; a destroy refused again stays queued for the next tick. The queue is snapshotted
     *       under the lock and replayed unlocked: destroying runs actor teardown hooks, which may
     *       reenter attach/detach/record on this lease and would self-deadlock a held non-recursive mutex.
     */
    TVector<FActorId> PendingSnapshot;
    {
        const HAL::TUniqueLock<HAL::FPlatformMutex> Lock( Mutex );
        PendingSnapshot = PendingDestroys;
        PendingDestroys.clear();
    }

    TVector<FActorId> StillPending;
    StillPending.reserve( PendingSnapshot.size() );
    Algo::ForEach( PendingSnapshot, [this, &StillPending] ( const FActorId InActorId ) noexcept
    {
        if ( World.HasActor( InActorId ) and not World.DestroyActor( InActorId ) )
        {
            StillPending.push_back( InActorId );
        }
    } );
    if ( not StillPending.empty() )
    {
        const HAL::TUniqueLock<HAL::FPlatformMutex> Lock( Mutex );
        PendingDestroys.insert( PendingDestroys.end(), StillPending.begin(), StillPending.end() );
    }

    Algo::ForEach( GuestActors, [this] ( TMap<FString, TVector<FActorId>>::value_type &InOutGuest ) noexcept
    {
        std::erase_if( InOutGuest.second, [this] ( const FActorId InActorId ) noexcept -> Bool
        {
            return not World.HasActor( InActorId );
        } );
    } );

    const HAL::TUniqueLock<HAL::FPlatformMutex> Lock( Mutex );
    if ( MeshAttachments.empty() ) [[likely]]
    {
        return;
    }

    TVector<FActorId> DeadActors;
    DeadActors.reserve( MeshAttachments.size() );
    Algo::ForEach( MeshAttachments, [this, &DeadActors] ( const TMap<FActorId, FMeshAttachment>::value_type &InEntry ) noexcept
    {
        if ( not World.HasActor( InEntry.first ) )
        {
            DeadActors.push_back( InEntry.first );
        }
    } );
    Algo::ForEach( DeadActors, [this] ( const FActorId InDeadActor ) noexcept
    {
        MeshAttachments.erase( InDeadActor );
    } );
}

/* */

void Lumen::Runtime::Internal::FWorldLease::RecordPendingDestroy ( const FActorId InActorId ) noexcept
{
    const HAL::TUniqueLock<HAL::FPlatformMutex> Lock( Mutex );
    PendingDestroys.push_back( InActorId );
}

/* */

void Lumen::Runtime::Internal::FWorldLease::ReleaseGuest ( const FStringView InGuest ) noexcept
{
    const auto Found = GuestActors.find( FString( InGuest ) );
    if ( Found == GuestActors.end() )
    {
        return;
    }

    /**
     * INFO: Taken out first: destroying runs actor teardown hooks, which may spawn as the same guest.
     */
    const TVector<FActorId> Actors = std::move( Found->second );
    GuestActors.erase( Found );
    Algo::ForEach( Actors, [this] ( const FActorId InActorId ) noexcept
    {
        if ( World.HasActor( InActorId ) and not World.DestroyActor( InActorId ) )
        {
            RecordPendingDestroy( InActorId );
        }
    } );
}

/* */

Lumen::Runtime::FEngineWorldModule::FEngineWorldModule ( FEngineBus &InBus ) noexcept
    : FEngineModule( InBus, "World" ), ActorTypes( MakeShared<Internal::FActorTypeCatalog>() )
{
    /* */
}

/* */

Lumen::Runtime::FEngineWorldModule::~FEngineWorldModule () noexcept
{
    OnStop();
}

/* */

Lumen::Runtime::TRuntimeResult<void> Lumen::Runtime::FEngineWorldModule::OnStartImpl () noexcept
{
    Advertise( Topics::World::TickFailed );
    Respond( Topics::World::Create, this, &FEngineWorldModule::OnCreateWorld );
    Respond( Topics::World::Share, this, &FEngineWorldModule::OnShareWorld );
    Respond( Topics::World::Find, this, &FEngineWorldModule::OnFindWorld );
    Respond( Topics::World::GetStatistics, this, &FEngineWorldModule::OnGetStatistics );
    Respond( Topics::World::RegisterActorType, this, &FEngineWorldModule::OnRegisterActorType );
    Advertise( Topics::World::UnregisterOwner );
    Subscribe( Topics::World::UnregisterOwner, this, &FEngineWorldModule::OnUnregisterOwner );
    LUMEN_TRY( OnRegisterActorType(
        FBusRequestContext{ .Caller = "World" },
        FActorTypeRegistration{ .Name = "StaticActor",
                                .Type = &Internal::TActorTypeOf<AStaticActor, FNoActorArguments>::Value } ) );
    Subscribe( Topics::Frame::Update, this, &FEngineWorldModule::OnTickUpdate );

    return {};
}

/* */

void Lumen::Runtime::FEngineWorldModule::OnStopImpl () noexcept
{
    for ( TSharedPtr<Internal::FWorldLease> &Lease : Worlds )
    {
        Lease->RequestClose();
        RetireWorldCaches( Bus, *Lease );
    }
    for ( TSharedPtr<Internal::FWorldLease> &Lease : RetiredWorlds )
    {
        Lease->RequestClose();
        RetireWorldCaches( Bus, *Lease );
    }

    Worlds.clear();
    RetiredWorlds.clear();
    ActorTypes->Types.Clear();

    /**
     * INFO: Once the provider is gone there is no game-thread drain left. An external lease that
     *       outlives the provider therefore releases the final storage on its releasing thread.
     */
}

/* */

Lumen::Runtime::TRuntimeResult<Lumen::FWorldOwner>
Lumen::Runtime::FEngineWorldModule::OnCreateWorld ( const FBusRequestContext &, const FWorldDesc &InDesc ) noexcept
{
    /**
     * INFO: The compiled-in descriptor gate: the FWorld constructor cannot fail, so the reserve
     *       bound and the policy enum are rejected here, before any storage exists.
     */
    if ( const TExpected<void, EWorldDescError> Valid = InDesc.Validate(); not Valid ) [[unlikely]]
    {
        FString Message;
        switch ( Valid.Error() )
        {
        case EWorldDescError::CapacityOutOfRange:
            Message = "World capacities exceed the construction reserve bound of ";
            Message += ToString( static_cast<UInt64>( MaxWorldCapacity ) );
            Message += ".";
            break;
        case EWorldDescError::InvalidTickFailurePolicy:
            Message = "Unknown tick failure policy (value ";
            Message += ToString( static_cast<UInt64>( InDesc.TickFailurePolicy ) );
            Message += ").";
            break;
        }
        return RuntimeFailure( ERuntimeStage::Init, ERuntimeErrorCode::InvalidDesc, std::move( Message ) );
    }

    TSharedRef<Internal::FWorldLease> Lease = MakeShared<Internal::FWorldLease>( InDesc, ActorTypes );
    Bus->RegisterActorEventCache( Lease->World.GetWorldId(), ActorEventCacheCapacity( InDesc.MaxActors ) );
    Worlds.emplace_back( Lease );
    return FWorldOwner( Lease );
}

/* */

Lumen::Runtime::TRuntimeResult<void> Lumen::Runtime::FEngineWorldModule::OnShareWorld ( const FBusRequestContext &InContext,
                                                                                        const FWorldShare &InShare ) noexcept
{
    LUMEN_EXPECT( Owner, RequireServiceOwner( InContext, Topics::World::Share.Name ) );
    if ( InShare.Name.empty() or not InShare.World.IsValid() ) [[unlikely]]
    {
        return RuntimeFailure( ERuntimeStage::Init, ERuntimeErrorCode::InvalidDesc, "Sharing needs a name and an open world." );
    }

    Internal::FWorldLease &Lease             = *InShare.World.Lease;
    const Internal::FWorldLease *const Named = FindSharedWorld( InShare.Name ).Get();
    if ( Named != nullptr and Named != &Lease ) [[unlikely]]
    {
        return RuntimeFailure( ERuntimeStage::Init, ERuntimeErrorCode::InvalidDesc,
                               std::format( "World '{}' is already shared by '{}'.", Named->SharedName, Named->SharedBy ) );
    }
    if ( not Lease.SharedBy.empty() and Lease.SharedBy != Owner ) [[unlikely]]
    {
        return RuntimeFailure( ERuntimeStage::Init, ERuntimeErrorCode::InvalidDesc,
                               std::format( "This world is already shared as '{}' by '{}'.", Lease.SharedName, Lease.SharedBy ) );
    }
    Lease.SharedName = InShare.Name;
    Lease.SharedBy   = Owner;
    return {};
}

/* */

Lumen::Runtime::TRuntimeResult<Lumen::FWorldControl>
Lumen::Runtime::FEngineWorldModule::OnFindWorld ( const FBusRequestContext &InContext, const FWorldQuery &InQuery ) noexcept
{
    LUMEN_EXPECT( Owner, RequireServiceOwner( InContext, Topics::World::Find.Name ) );
    if ( TSharedPtr<Internal::FWorldLease> Lease = FindSharedWorld( InQuery.Name ); Lease.IsValid() )
    {
        return FWorldControl( std::move( Lease ), FString( Owner ) );
    }

    FString Listed;
    Algo::ForEach( Worlds, [&Listed] ( const TSharedPtr<Internal::FWorldLease> &InLease ) noexcept
    {
        if ( not InLease->IsCloseRequested() and not InLease->SharedName.empty() )
        {
            AppendSeparated( Listed, InLease->SharedName, ", " );
        }
    } );
    return RuntimeFailure(
        ERuntimeStage::Update, ERuntimeErrorCode::InvalidDesc,
        std::format( "No world is shared as '{}' (shared: {}).", InQuery.Name, Listed.empty() ? FString( "none" ) : Listed ) );
}

/* */

Lumen::FWorldStatistics
Lumen::Runtime::FEngineWorldModule::OnGetStatistics ( const FBusRequestContext & /** InContext */,
                                                      const FWorldStatisticsQuery & /** InQuery */ ) noexcept
{
    FWorldStatistics Statistics;
    Algo::ForEach( Worlds, [&Statistics] ( const TSharedPtr<Internal::FWorldLease> &InLease ) noexcept
    {
        if ( InLease->IsCloseRequested() )
        {
            return;
        }
        ++Statistics.WorldCount;
        Statistics.ActorCount += InLease->World.GetActorCount();
        Statistics.EntityCount += InLease->World.GetSpatialRegistry().GetCommittedView().EntityIDs.size();
        Statistics.MeshCount += InLease->World.GetAttachedMeshCount();
    } );
    return Statistics;
}

/* */

Lumen::Runtime::TRuntimeResult<void>
Lumen::Runtime::FEngineWorldModule::OnRegisterActorType ( const FBusRequestContext &InContext,
                                                          const FActorTypeRegistration &InRegistration ) noexcept
{
    if ( InRegistration.Name.empty() or InRegistration.Type == nullptr ) [[unlikely]]
    {
        return RuntimeFailure( ERuntimeStage::Init, ERuntimeErrorCode::InvalidDesc,
                               "An actor type registration needs a name and a type." );
    }

    const Internal::FActorType *Type = InRegistration.Type;
    const auto Registered            = ActorTypes->Types.Register(
        InRegistration.Name, InContext.Caller, std::move( Type ),
        [] ( const FStringView, const Internal::FActorType *const InStored, const Internal::FActorType *const InNew ) noexcept
    {
        return InStored->TypeToken == InNew->TypeToken;
    } );
    if ( not Registered )
    {
        FString Message = "Actor type '";
        Message += Registered.Error().Name;
        Message += "' is already registered by '";
        Message += Registered.Error().Owner;
        Message += "' for another class.";
        return RuntimeFailure( ERuntimeStage::Init, ERuntimeErrorCode::InvalidDesc, std::move( Message ) );
    }
    return {};
}

/* */

void Lumen::Runtime::FEngineWorldModule::OnUnregisterOwner ( const FServiceOwnerRelease &InRelease ) noexcept
{
    ActorTypes->Types.ReleaseOwner( InRelease.Owner );

    /**
     * INFO: Copied: the teardown hooks of a destroyed actor may create worlds or stop this module.
     */
    const TVector<TSharedPtr<Internal::FWorldLease>> Leases = Worlds;
    Algo::ForEach( Leases, [&InRelease] ( const TSharedPtr<Internal::FWorldLease> &InLease ) noexcept
    {
        if ( InLease->SharedBy == InRelease.Owner )
        {
            InLease->SharedName.clear();
            InLease->SharedBy.clear();
        }
        InLease->ReleaseGuest( InRelease.Owner );
    } );
}

/* */

void Lumen::Runtime::FEngineWorldModule::OnTickUpdate ( const FBusFrameTick &InTick ) noexcept
{

    for ( USize Index = 0ULL; Index < Worlds.size(); )
    {
        /**
         * INFO: The lease is copied by value, never referenced out of Worlds: relay handlers
         *       run inside DispatchActorEvents below and may create worlds (vector growth) or
         *       stop this module (Worlds clear), either of which would dangle an element ref.
         */
        TSharedPtr<Internal::FWorldLease> Lease = Worlds[Index];
        if ( Lease->IsCloseRequested() )
        {
            RetireWorld( Index );
            continue;
        }

        /**
         * INFO: Tries to tick the world, publishes an error if it fails.
         *       The module also logs each distinct failure once: TickFailed may
         *       have no subscriber when no game module is composed.
         */

        const TExpected<FWorldTickResult, EWorldTickError> Result = Lease->World.Tick( InTick.DeltaSeconds );
        if ( not Result )
        {
            Publish( Topics::World::TickFailed, Result.Error() );
            if ( not Lease->LastLoggedTickError or *Lease->LastLoggedTickError != Result.Error() )
            {
                LUMEN_LOG_ERROR( LogRuntimeWorld, "World tick failed (error {}).", Lumen::Meta::EnumName( Result.Error() ) );
                Lease->LastLoggedTickError.Emplace( Result.Error() );
            }

            /**
             * INFO: The per-world policy is applied by the provider itself: fail-fast worlds ask
             *       the runtime loop to exit (effective at the next frame boundary), Continue
             *       worlds keep the diagnostic above and nothing else.
             */
            if ( Lease->TickFailurePolicy == ETickFailurePolicy::RequestExit )
            {
                Send( Topics::Engine::ExitRequested, FBusExitRequested{} );
            }
        }
        else
        {
            Lease->LastLoggedTickError.Reset();
            Lease->LastCompletedFrame.store( Result->FrameIndex, std::memory_order_relaxed );
            Lease->Journal.Clear();

            /**
             * INFO: Relay publication runs after the tick, on this game thread, and strictly
             *       after the journal clear above: a relay subscriber that Sends a command back
             *       journals it for frame N+1, which a later clear would silently erase.
             *       Failed ticks publish nothing (see EngineBus.hpp Relay contract).
             */
            Bus->DispatchActorEvents( Lease->World.GetWorldId(), Lease->World.GetPendingEvents() );
        }

        /**
         * INFO: What is kept for destroyed actors (mesh handles, guest records) is released here, for every live lease and
         *       whether the tick succeeded or not. Close-requested leases never reach this point:
         *       they are retired above and RequestClose already released their handles.
         */
        Lease->RetireDeadActors();

        /**
         * INFO: Snapshot publication failures never mask the tick result, so
         *       they are observed here through the world's last-error channel.
         */

        if ( const TOptional<FRenderSnapshotError> RenderError = Lease->World.GetLastRenderError(); RenderError.HasValue() )
        {
            if ( not Lease->LastLoggedRenderError or *Lease->LastLoggedRenderError != *RenderError )
            {
                LUMEN_LOG_WARNING( LogRuntimeWorld,
                                   "World render snapshot rejected (code {}, record {}, required {}, capacity {}).",
                                   Lumen::Meta::EnumName( RenderError->Code ), Lumen::Meta::EnumName( RenderError->RecordType ),
                                   RenderError->RequiredCount, RenderError->Capacity );
                Lease->LastLoggedRenderError.Emplace( *RenderError );
            }
        }
        else
        {
            Lease->LastLoggedRenderError.Reset();
        }

        if ( const TOptional<EReplicationError> ReplicationError = Lease->World.GetLastReplicationError();
             ReplicationError.HasValue() and
             ( not Lease->LastLoggedReplicationError or *Lease->LastLoggedReplicationError != *ReplicationError ) )
        {
            LUMEN_LOG_WARNING( LogRuntimeWorld, "World replication failed (error {}).",
                               Lumen::Meta::EnumName( *ReplicationError ) );
            Lease->LastLoggedReplicationError.Emplace( *ReplicationError );
        }

        ++Index;
    }

    DrainRetiredWorlds();
}

/* */

Lumen::TSharedPtr<Lumen::Runtime::Internal::FWorldLease>
Lumen::Runtime::FEngineWorldModule::FindSharedWorld ( const FStringView InName ) const noexcept
{
    const auto *const Found = Algo::FindIf( Worlds, [InName] ( const TSharedPtr<Internal::FWorldLease> &InLease ) noexcept -> Bool
    {
        return not InLease->IsCloseRequested() and not InLease->SharedName.empty() and
               EqualsIgnoreCase( InLease->SharedName, InName );
    } );
    return Found != nullptr ? *Found : TSharedPtr<Internal::FWorldLease>{};
}

/* */

void Lumen::Runtime::FEngineWorldModule::RetireWorld ( const USize InIndex ) noexcept
{
    TSharedPtr<Internal::FWorldLease> &Lease = Worlds[InIndex];
    LUMEN_ASSERT( Lease.IsValid() and Lease->IsCloseRequested() );

    /**
     * INFO: Retiring a world unregisters its event cache and purges its relay entries at the
     *       same point, so create/destroy churn cannot accumulate inert relays until stop.
     */
    RetireWorldCaches( Bus, *Lease );

    if ( Lease.GetSharedReferenceCount() > 1ULL )
    {
        RetiredWorlds.emplace_back( std::move( Lease ) );
    }
    Worlds.erase( Worlds.begin() + static_cast<ISize>( InIndex ) );
}

/* */

void Lumen::Runtime::FEngineWorldModule::DrainRetiredWorlds () noexcept
{
    for ( USize Index = 0ULL; Index < RetiredWorlds.size(); )
    {
        if ( RetiredWorlds[Index].GetSharedReferenceCount() == 1ULL )
        {
            RetiredWorlds.erase( RetiredWorlds.begin() + static_cast<ISize>( Index ) );
        }
        else
        {
            ++Index;
        }
    }
}
