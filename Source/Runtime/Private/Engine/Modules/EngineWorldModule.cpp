/**
 * @file EngineWorldModule.cpp
 * @brief Implementation of Engine World Module.
 */

#include <Engine/Modules/EngineWorldModule.hpp>
#include <Services/WorldService.hpp>

/**
 * Public
 */

Lumen::Runtime::FEngineWorldModule( FEngineBus &InBus ) noexcept : FEngineModule( InBus, "World" )
{
    /* */
}

Lumen::Runtime::FEngineWorldModule::~FEngineWorldModule () noexcept
{
    OnStop();
}

/* */

Lumen::Runtime::TRuntimeResult<void> Lumen::Runtime::FEngineWorldModule::OnStart () noexcept
{
    /** INFO: Advertise tick failed topic */
    Advertise( Topics::World::TickFailed );
    /** INFO: Respond to create world topic */
    Respond( Topics::World::Create, this, &FEngineWorldModule::OnCreateWorld );
    /** INFO: Subscribe to frame update topic */
    Subscribe( Topics::Frame::Update, this, &FEngineWorldModule::OnTickUpdate );

    return {};
}

void Lumen::Runtime::FEngineWorldModule::OnStop () noexcept
{
    Algo::ForEach( Worlds, [] ( TSharedPtr<Internal::FWorldLease> &Lease ) noexcept -> void
    {
        ReleaseWorld( *Lease );
    } );
    Worlds.reset();
    FEngineModule::OnStop();
}

/**
 * Private
 */

Lumen::Runtime::TRuntimeResult<void> Lumen::Runtime::FEngineWorldModule::OnCreateWorld ( const FWorldDesc &InDesc ) noexcept
{
    /** INFO: Backend allocates FWorld + Journal */
    TSharedPtr<Internal::FWorldLease> Lease = MakeShared<Internal::FWorldLease>( InDesc );

    if ( not Lease.IsValid() ) [[unlikely]]
    {
        return RuntimeFailure( "World allocation failed." );
    }

    Lease->Owner = this;
    Worlds.push_back( Lease );

    return FWorldHandle{ Lease };
}

void Lumen::Runtime::FEngineWorldModule::OnTickUpdate ( const FBusFrameTick &InTick ) noexcept
{
    for ( TSharedPtr<Internal::FWorldLease> &Lease : Worlds )
    {

        if ( not Lease.IsValid() )
        {
            continue;
        }

        /** INFO: Backend tries tick once per frame. */
        const auto Result = Lease->World->TryTick( InTick.DeltaSeconds );

        if ( not Result )
        {
            Publish( Topics::World::TickFailed, FWorldTickFailed{ Result.Error() } );
        }
        else
        {
            Lease->LastCompletedFrame += 1ULL;
        }
    }
}

void Lumen::Runtime::FEngineWorldModule::ReleaseWorld ( Internal::FWorldLease &Lease ) noexcept
{
    /** INFO: Backend: the shared lease can survive via a renderer. */
    InLease.Owner = nullptr;
}
