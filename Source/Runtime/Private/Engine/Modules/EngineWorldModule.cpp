/**
 * @file EngineWorldModule.cpp
 * @brief World creation, stable scheduling, logical closure and deferred storage drain.
 */

#include <Engine/Modules/EngineWorldLease.hpp>
#include <Engine/Modules/EngineWorldModule.hpp>

#include <Logging/Logger.hpp>
#include <Meta/Reflection.hpp>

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
[[nodiscard]] Lumen::USize ActorEventCacheCapacity ( const Lumen::USize InMaxActors ) noexcept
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

Lumen::Runtime::Internal::FWorldLease::FWorldLease ( const FWorldDesc &InDesc ) noexcept : World( InDesc )
{
    Journal.Reserve( FWorldIngressJournal::DefaultCapacity );
    World.SetIngressJournal( &Journal );
}

/* */

void Lumen::Runtime::Internal::FWorldLease::RequestClose () noexcept
{
    bCloseRequested.store( true, std::memory_order_release );
}

/* */

Lumen::Bool Lumen::Runtime::Internal::FWorldLease::IsCloseRequested () const noexcept
{
    return bCloseRequested.load( std::memory_order_acquire );
}

/* */

Lumen::Runtime::FEngineWorldModule::FEngineWorldModule ( FEngineBus &InBus ) noexcept : FEngineModule( InBus, "World" )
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

    /**
     * INFO: Once the provider is gone there is no game-thread drain left. An external lease that
     *       outlives the provider therefore releases the final storage on its releasing thread.
     */
}

/* */

Lumen::Runtime::TRuntimeResult<Lumen::FWorldOwner>
Lumen::Runtime::FEngineWorldModule::OnCreateWorld ( const FBusRequestContext &, const FWorldDesc &InDesc ) noexcept
{
    TSharedRef<Internal::FWorldLease> Lease = MakeShared<Internal::FWorldLease>( InDesc );
    Bus->RegisterActorEventCache( Lease->World.GetWorldId(), ActorEventCacheCapacity( InDesc.MaxActors ) );
    Worlds.emplace_back( Lease );
    return FWorldOwner( Lease );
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

        const TExpected<FWorldTickResult, EWorldTickError> Result = Lease->World.TryTick( InTick.DeltaSeconds );
        if ( not Result )
        {
            Publish( Topics::World::TickFailed, Result.Error() );
            if ( not Lease->LastLoggedTickError or *Lease->LastLoggedTickError != Result.Error() )
            {
                LUMEN_LOG_ERROR( LogRuntimeWorld, "World tick failed (error {}).", Lumen::Meta::EnumName( Result.Error() ) );
                Lease->LastLoggedTickError.Emplace( Result.Error() );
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
