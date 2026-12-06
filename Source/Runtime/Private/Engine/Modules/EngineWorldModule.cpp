/**
 * @file EngineWorldModule.cpp
 * @brief World creation, stable scheduling and lease invalidation.
 */

#include "Algo/ForEach.hpp"
#include <Engine/Modules/EngineWorldLease.hpp>
#include <Engine/Modules/EngineWorldModule.hpp>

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

Lumen::Runtime::TRuntimeResult<void> Lumen::Runtime::FEngineWorldModule::OnStart () noexcept
{
    Advertise( Topics::World::TickFailed );
    Respond( Topics::World::Create, this, &FEngineWorldModule::OnCreateWorld );
    Subscribe<&FEngineWorldModule::OnTickUpdate>( Topics::Frame::Update, this );

    return {};
}

/* */

void Lumen::Runtime::FEngineWorldModule::OnStop () noexcept
{
    FEngineModule::OnStop();

    Algo::ForEach( Worlds, [] ( TSharedPtr<Internal::FWorldLease> &Lease )
    {
        if ( Lease.IsValid() )
        {
            Lease->Owner = nullptr;
        }
    } );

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
         */

        const TExpected<FWorldTickResult, EWorldTickError> Result = Lease->World.TryTick( InTick.DeltaSeconds );
        if ( not Result )
        {
            Publish( Topics::World::TickFailed, Result.Error() );
            continue;
        }

        Lease->LastCompletedFrame = Result->FrameIndex;
        Lease->Journal.Clear();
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
