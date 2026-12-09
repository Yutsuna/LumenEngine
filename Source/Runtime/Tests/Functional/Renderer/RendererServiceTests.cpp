/**
 * @file RendererServiceTests.cpp
 * @brief Functional tests for RegisterGeometry queueing and session descriptor plumbing.
 */

#include <Engine/Modules/EngineRendererModule.hpp>
#include <Engine/Modules/EngineWorldModule.hpp>
#include <Tests/UnitTest.hpp>
#include <Thread/Thread.hpp>

#include <type_traits>
#include <utility>

namespace Lumen
{

namespace
{
    [[nodiscard]] Runtime::FEngineConfig MakeConfig () noexcept
    {
        Runtime::FEngineConfig Config;
        Config.RenderingConfig.WindowWidth  = 64U;
        Config.RenderingConfig.WindowHeight = 64U;
        return Config;
    }

    [[nodiscard]] FWorldOwner CreateWorld ( Runtime::FEngineBus &InBus )
    {
        TExpected<Runtime::TRuntimeResult<FWorldOwner>, Runtime::EBusError> Created =
            InBus.Request( Topics::World::Create, FWorldDesc{ .MaxActors = 1ULL } );
        LUMEN_CHECK_HAS_VALUE( Created );
        LUMEN_CHECK_HAS_VALUE( *Created );
        return std::move( **Created );
    }

    [[nodiscard]] FRenderGeometryAssetDesc MakeGeometry ( const FRenderAssetId InId ) noexcept
    {
        static constexpr Maths::FVec3f Positions[] = {
            Maths::FVec3f( 0.0F, 0.62F, 0.0F ),
            Maths::FVec3f( -0.62F, -0.45F, 0.0F ),
            Maths::FVec3f( 0.62F, -0.45F, 0.0F ),
        };
        static constexpr UInt32 Indices[] = { 0U, 1U, 2U };
        return {
            .Id        = InId,
            .Positions = { Positions },
            .Indices   = { Indices },
        };
    }

    [[nodiscard]] FRenderSessionDesc MakeSessionDesc ( const FWorldOwner &InWorld ) noexcept
    {
        return {
            .World         = InWorld,
            .Feature       = {},
            .Shaders       = {},
            .ProxyCapacity = 8ULL,
            .AssetCapacity = 8ULL,
        };
    }

    struct FRendererServiceFixture
    {
        Runtime::FEngineConfig Config = MakeConfig();
        Runtime::FEngineBus Bus;
        Runtime::FEngineWorldModule WorldModule{ Bus };
        Runtime::FEngineRendererModule RendererModule{ Bus, Config };

        FRendererServiceFixture ()
        {
            LUMEN_CHECK_HAS_VALUE( WorldModule.OnStart() );
            LUMEN_CHECK_HAS_VALUE( RendererModule.OnStart() );
            Bus.Advertise( Topics::Frame::Update, "Test" );
            Bus.Advertise( Topics::Frame::PreRender, "Test" );
        }
    };

    static_assert( std::is_copy_constructible_v<FRenderSession> );
    static_assert( std::is_copy_assignable_v<FRenderSession> );
    static_assert( std::is_nothrow_copy_constructible_v<FRenderSession> );
    static_assert( std::is_nothrow_move_assignable_v<FRenderSession> );
    static_assert( std::is_nothrow_destructible_v<FRenderSession> );
    static_assert( noexcept( std::declval<FRenderSession &>().Reset() ) );

    [[nodiscard]] TExpected<FOpenSessionResult, Runtime::EBusError> RequestOpenSession ( FRendererServiceFixture &InFixture,
                                                                                         const FWorldOwner &InWorld )
    {
        return InFixture.Bus.Request( Topics::Renderer::OpenSession, MakeSessionDesc( InWorld ) );
    }

    [[nodiscard]] FRenderSession OpenSession ( FRendererServiceFixture &InFixture, const FWorldOwner &InWorld )
    {
        auto Opened = RequestOpenSession( InFixture, InWorld );
        LUMEN_CHECK_HAS_VALUE( Opened );
        LUMEN_CHECK_HAS_VALUE( *Opened );
        return std::move( **Opened );
    }
} // namespace

LUMEN_TEST( RegisterGeometryService, QueuesGeometryBeforeSession )
{
    FRendererServiceFixture Fixture;

    const TExpected<FRegisterGeometryResult, Runtime::EBusError> Registered =
        Fixture.Bus.Request( Topics::Renderer::RegisterGeometry, MakeGeometry( FRenderAssetId{ 7ULL } ) );

    LUMEN_CHECK_HAS_VALUE( Registered );
    LUMEN_CHECK_HAS_VALUE( *Registered );
}

LUMEN_TEST( RegisterGeometryService, InvalidGeometryFailsOpenSession )
{
    FRendererServiceFixture Fixture;
    FWorldOwner World = CreateWorld( Fixture.Bus );

    /**
     * INFO: The request copies the spans without validating them: validity and capacity are
     *       enforced by the renderer at OpenSession, the first point where capacities are known.
     */

    const TExpected<FRegisterGeometryResult, Runtime::EBusError> Queued =
        Fixture.Bus.Request( Topics::Renderer::RegisterGeometry, MakeGeometry( FRenderAssetId{} ) );
    LUMEN_CHECK_HAS_VALUE( Queued );
    LUMEN_CHECK_HAS_VALUE( *Queued );

    const TExpected<FOpenSessionResult, Runtime::EBusError> Opened =
        Fixture.Bus.Request( Topics::Renderer::OpenSession, MakeSessionDesc( World ) );

    LUMEN_CHECK_HAS_VALUE( Opened );
    LUMEN_CHECK_HAS_ERROR( *Opened );
    LUMEN_CHECK_EQ( ( *Opened ).Error().Code, ERendererError::InvalidDesc );
}

LUMEN_TEST( RegisterGeometryService, InvalidGeometryClearsQueue )
{
    FRendererServiceFixture Fixture;
    FWorldOwner World = CreateWorld( Fixture.Bus );

    const TExpected<FRegisterGeometryResult, Runtime::EBusError> Queued =
        Fixture.Bus.Request( Topics::Renderer::RegisterGeometry, MakeGeometry( FRenderAssetId{} ) );
    LUMEN_CHECK_HAS_VALUE( Queued );
    LUMEN_CHECK_HAS_VALUE( *Queued );

    const TExpected<FOpenSessionResult, Runtime::EBusError> Rejected =
        Fixture.Bus.Request( Topics::Renderer::OpenSession, MakeSessionDesc( World ) );

    LUMEN_CHECK_HAS_VALUE( Rejected );
    LUMEN_CHECK_HAS_ERROR( *Rejected );
    LUMEN_CHECK_EQ( ( *Rejected ).Error().Code, ERendererError::InvalidDesc );

    /**
     * INFO: The rejected entry dropped the queue: registering valid geometry and opening with
     *       zero proxy capacity now fails inside Start (capacities), not at registration.
     */

    const TExpected<FRegisterGeometryResult, Runtime::EBusError> QueuedAgain =
        Fixture.Bus.Request( Topics::Renderer::RegisterGeometry, MakeGeometry( FRenderAssetId{ 7ULL } ) );
    LUMEN_CHECK_HAS_VALUE( QueuedAgain );
    LUMEN_CHECK_HAS_VALUE( *QueuedAgain );

    FRenderSessionDesc Desc                                        = MakeSessionDesc( World );
    Desc.ProxyCapacity                                             = 0ULL;
    const TExpected<FOpenSessionResult, Runtime::EBusError> Opened = Fixture.Bus.Request( Topics::Renderer::OpenSession, Desc );

    LUMEN_CHECK_HAS_VALUE( Opened );
    LUMEN_CHECK_HAS_ERROR( *Opened );
    LUMEN_CHECK_TRUE( ( *Opened ).Error().Message.find( "capacities" ) != FString::npos );
}

LUMEN_TEST( RegisterGeometryService, SessionCapacitiesReachRendererStart )
{
    FRendererServiceFixture Fixture;
    FWorldOwner World = CreateWorld( Fixture.Bus );

    const TExpected<FRegisterGeometryResult, Runtime::EBusError> Queued =
        Fixture.Bus.Request( Topics::Renderer::RegisterGeometry, MakeGeometry( FRenderAssetId{ 7ULL } ) );
    LUMEN_CHECK_HAS_VALUE( Queued );
    LUMEN_CHECK_HAS_VALUE( *Queued );

    FRenderSessionDesc Desc                                        = MakeSessionDesc( World );
    Desc.ProxyCapacity                                             = 0ULL;
    const TExpected<FOpenSessionResult, Runtime::EBusError> Opened = Fixture.Bus.Request( Topics::Renderer::OpenSession, Desc );

    LUMEN_CHECK_HAS_VALUE( Opened );
    LUMEN_CHECK_HAS_ERROR( *Opened );
    LUMEN_CHECK_EQ( ( *Opened ).Error().Code, ERendererError::InvalidDesc );
    LUMEN_CHECK_TRUE( ( *Opened ).Error().Message.find( "capacities" ) != FString::npos );
}

LUMEN_TEST( RegisterGeometryService, QueuesAgainAfterRejectedOpen )
{
    FRendererServiceFixture Fixture;
    FWorldOwner World = CreateWorld( Fixture.Bus );

    const TExpected<FRegisterGeometryResult, Runtime::EBusError> Queued =
        Fixture.Bus.Request( Topics::Renderer::RegisterGeometry, MakeGeometry( FRenderAssetId{ 7ULL } ) );
    LUMEN_CHECK_HAS_VALUE( Queued );
    LUMEN_CHECK_HAS_VALUE( *Queued );

    FRenderSessionDesc Desc                                        = MakeSessionDesc( World );
    Desc.AssetCapacity                                             = 0ULL;
    const TExpected<FOpenSessionResult, Runtime::EBusError> Opened = Fixture.Bus.Request( Topics::Renderer::OpenSession, Desc );

    LUMEN_CHECK_HAS_VALUE( Opened );
    LUMEN_CHECK_HAS_ERROR( *Opened );

    /**
     * INFO: A rejected open keeps the queued geometry for a retry; registering more stays legal
     *       until a session actually opens.
     */

    const TExpected<FRegisterGeometryResult, Runtime::EBusError> QueuedAgain =
        Fixture.Bus.Request( Topics::Renderer::RegisterGeometry, MakeGeometry( FRenderAssetId{ 9ULL } ) );
    LUMEN_CHECK_HAS_VALUE( QueuedAgain );
    LUMEN_CHECK_HAS_VALUE( *QueuedAgain );
}

LUMEN_TEST( RegisterGeometryService, RejectsGeometryAfterSessionOpens )
{
    FRendererServiceFixture Fixture;
    FWorldOwner World = CreateWorld( Fixture.Bus );

    /**
     * INFO: Characterization (Phase 0 of the Game SDK pivot): geometry is
     *       only accepted before OpenSession. Once a session is active the
     *       request is rejected with InvalidState instead of being queued
     *       forever. Session-independent assets with ordered create/release
     *       commands (plan §5.2) will flip this to success.
     */

    const TExpected<FRegisterGeometryResult, Runtime::EBusError> Queued =
        Fixture.Bus.Request( Topics::Renderer::RegisterGeometry, MakeGeometry( FRenderAssetId{ 7ULL } ) );
    LUMEN_CHECK_HAS_VALUE( Queued );
    LUMEN_CHECK_HAS_VALUE( *Queued );

    TExpected<FOpenSessionResult, Runtime::EBusError> Opened =
        Fixture.Bus.Request( Topics::Renderer::OpenSession, MakeSessionDesc( World ) );
    LUMEN_CHECK_HAS_VALUE( Opened );
    LUMEN_CHECK_HAS_VALUE( *Opened );

    FRenderSession Session = std::move( **Opened );
    LUMEN_CHECK_TRUE( Session.IsActive() );

    const TExpected<FRegisterGeometryResult, Runtime::EBusError> Late =
        Fixture.Bus.Request( Topics::Renderer::RegisterGeometry, MakeGeometry( FRenderAssetId{ 9ULL } ) );
    LUMEN_CHECK_HAS_VALUE( Late );
    LUMEN_CHECK_HAS_ERROR( *Late );
    LUMEN_CHECK_EQ( ( *Late ).Error().Code, ERendererError::InvalidState );
    LUMEN_CHECK_TRUE( ( *Late ).Error().Message.find( "before a render session is opened" ) != FString::npos );
}

LUMEN_TEST( FRenderSession_Copy, LastReleaseDefersDrainToProvider )
{
    FRendererServiceFixture Fixture;
    FWorldOwner World      = CreateWorld( Fixture.Bus );
    FRenderSession Session = OpenSession( Fixture, World );
    FRenderSession Copy    = Session;
    FRenderSession Assigned;
    Assigned = Copy;

    Session.Reset();
    LUMEN_CHECK_TRUE( Copy.IsActive() );
    auto StillOpen = RequestOpenSession( Fixture, World );
    LUMEN_CHECK_HAS_VALUE( StillOpen );
    LUMEN_CHECK_HAS_ERROR( *StillOpen );
    LUMEN_CHECK_EQ( ( *StillOpen ).Error().Code, ERendererError::AlreadyRunning );

    Assigned.Reset();
    LUMEN_CHECK_TRUE( Copy.IsActive() );
    Copy.Reset();

    const auto LateGeometry = Fixture.Bus.Request( Topics::Renderer::RegisterGeometry, MakeGeometry( FRenderAssetId{ 11ULL } ) );
    LUMEN_CHECK_HAS_VALUE( LateGeometry );
    LUMEN_CHECK_HAS_ERROR( *LateGeometry );
    LUMEN_CHECK_EQ( ( *LateGeometry ).Error().Code, ERendererError::InvalidState );

    /**
     * INFO: OpenSession is itself a provider drain point. The PreRender drain is exercised separately below.
     */
    auto Reopened = RequestOpenSession( Fixture, World );
    LUMEN_CHECK_HAS_VALUE( Reopened );
    LUMEN_CHECK_HAS_VALUE( *Reopened );
    Session = std::move( **Reopened );

    Session.Reset();
    Fixture.Bus.Publish( Topics::Frame::PreRender, Runtime::FBusFrameTick{} );
    auto ReopenedAfterTick = RequestOpenSession( Fixture, World );
    LUMEN_CHECK_HAS_VALUE( ReopenedAfterTick );
    LUMEN_CHECK_HAS_VALUE( *ReopenedAfterTick );
    Session = std::move( **ReopenedAfterTick );
}

LUMEN_TEST( FRenderSession_Release, WorkerReleaseOnlyRequestsDeferredClosure )
{
    FRendererServiceFixture Fixture;
    FWorldOwner World      = CreateWorld( Fixture.Bus );
    FRenderSession Session = OpenSession( Fixture, World );
    TAtomic<Bool> bWorkerReady{ false };
    TAtomic<Bool> bRelease{ false };

    FThread ReleaseThread( [WorkerSession = Session, &bWorkerReady, &bRelease] () mutable noexcept
    {
        bWorkerReady.store( true, std::memory_order_release );
        while ( not bRelease.load( std::memory_order_acquire ) )
        {
            FThread::Yield();
        }
        WorkerSession.Reset();
    } );
    LUMEN_CHECK_TRUE( ReleaseThread.IsJoinable() );
    while ( not bWorkerReady.load( std::memory_order_acquire ) )
    {
        FThread::Yield();
    }

    Session.Reset();
    bRelease.store( true, std::memory_order_release );
    ReleaseThread.Join();

    const auto LateGeometry = Fixture.Bus.Request( Topics::Renderer::RegisterGeometry, MakeGeometry( FRenderAssetId{ 12ULL } ) );
    LUMEN_CHECK_HAS_VALUE( LateGeometry );
    LUMEN_CHECK_HAS_ERROR( *LateGeometry );
    LUMEN_CHECK_EQ( ( *LateGeometry ).Error().Code, ERendererError::InvalidState );

    Fixture.Bus.Publish( Topics::Frame::PreRender, Runtime::FBusFrameTick{} );
    FRenderSession Reopened = OpenSession( Fixture, World );
    LUMEN_CHECK_TRUE( Reopened.IsActive() );
}

LUMEN_TEST( FRenderSession_WorldLifetime, ClosedWorldStorageSurvivesUntilSessionDrain )
{
    FRendererServiceFixture Fixture;
    FWorldOwner World          = CreateWorld( Fixture.Bus );
    FWorldHandle RetainedWorld = World;
    FRenderSession Session     = OpenSession( Fixture, World );
    Fixture.Bus.Publish( Topics::Frame::Update, Runtime::FBusFrameTick{} );

    World.Reset();
    LUMEN_CHECK_FALSE( RetainedWorld.IsValid() );
    LUMEN_CHECK_TRUE( Session.IsActive() );

    Fixture.Bus.Publish( Topics::Frame::Update, Runtime::FBusFrameTick{} );
    Fixture.Bus.Publish( Topics::Frame::PreRender, Runtime::FBusFrameTick{} );
    LUMEN_CHECK_TRUE( Session.IsActive() );
    LUMEN_CHECK_EQ( RetainedWorld.GetLastCompletedFrame(), 1ULL );

    Session.Reset();
    Fixture.Bus.Publish( Topics::Frame::PreRender, Runtime::FBusFrameTick{} );
    const auto Rejected = Fixture.Bus.Request( Topics::Renderer::OpenSession, MakeSessionDesc( World ) );
    LUMEN_CHECK_HAS_VALUE( Rejected );
    LUMEN_CHECK_HAS_ERROR( *Rejected );
    LUMEN_CHECK_EQ( ( *Rejected ).Error().Code, ERendererError::InvalidDesc );
}

} // namespace Lumen
