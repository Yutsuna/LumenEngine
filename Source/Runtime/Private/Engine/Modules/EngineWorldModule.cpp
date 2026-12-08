/**
 * @file EngineWorldModule.cpp
 * @brief World creation, stable scheduling and lease invalidation.
 */

#include <Engine/Modules/EngineWorldLease.hpp>
#include <Engine/Modules/EngineWorldModule.hpp>

#include <Logging/Logger.hpp>
#include <Meta/Reflection.hpp>

LUMEN_LOG_DEFINE_CATEGORY( LogRuntimeWorld, "RuntimeWorld" );

/**
 * Public
 */

Lumen::Runtime::Internal::FWorldLease::FWorldLease ( const FWorldDesc &InDesc ) noexcept : World( InDesc )
{
    Journal.Reserve( FWorldIngressJournal::DefaultCapacity );
    World.SetIngressJournal( &Journal );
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
    Subscribe<&FEngineWorldModule::OnTickUpdate>( Topics::Frame::Update, this );

    return {};
}

/* */

void Lumen::Runtime::FEngineWorldModule::OnStopImpl () noexcept
{
    for ( TSharedPtr<Internal::FWorldLease> &Lease : Worlds )
    {
        if ( Lease.IsValid() )
        {
            Lease->Owner = nullptr;
        }
    }

    Worlds.clear();
}

/* */

Lumen::Runtime::TRuntimeResult<Lumen::FWorldHandle>
Lumen::Runtime::FEngineWorldModule::OnCreateWorld ( const FWorldDesc &InDesc ) noexcept
{
    TSharedRef<Internal::FWorldLease> Lease = MakeShared<Internal::FWorldLease>( InDesc );
    Lease->Owner                            = this;

    Worlds.emplace_back( Lease );
    return FWorldHandle( Lease );
}

/* */

void Lumen::Runtime::FEngineWorldModule::OnTickUpdate ( const FBusFrameTick &InTick ) noexcept
{

    for ( TSharedPtr<Internal::FWorldLease> &Lease : Worlds )
    {

        if ( not Lease.IsValid() )
        {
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
            Lease->LastCompletedFrame = Result->FrameIndex;
            Lease->Journal.Clear();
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
    }
}

/* */

void Lumen::Runtime::FEngineWorldModule::ReleaseWorld ( Internal::FWorldLease &InLease ) noexcept
{
    for ( USize Index = 0ULL; Index < Worlds.size(); ++Index )
    {

        if ( Worlds[Index].Get() == &InLease )
        {
            Worlds.erase( Worlds.begin() + static_cast<ISize>( Index ) );
            break;
        }
    }

    InLease.Owner = nullptr;
}
