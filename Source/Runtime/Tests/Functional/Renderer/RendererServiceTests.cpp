/**
 * @file RendererServiceTests.cpp
 * @brief Functional tests for session-independent geometry assets and session plumbing.
 */

#include <Engine/Modules/EngineEnvironmentModule.hpp>
#include <Engine/Modules/EngineRendererModule.hpp>
#include <Engine/Modules/EngineShaderModule.hpp>
#include <Engine/Modules/EngineWorldModule.hpp>
#include <HAL/PlatformTime.hpp>
#include <Services/WorldServiceTestAccess.hpp>
#include <Tests/UnitTest.hpp>
#include <Thread/Thread.hpp>

#include <type_traits>
#include <utility>

namespace Lumen
{

namespace
{
    Runtime::FEngineConfig MakeConfig () noexcept
    {
        Runtime::FEngineConfig Config;
        Config.RenderingConfig.WindowWidth  = 64U;
        Config.RenderingConfig.WindowHeight = 64U;
        return Config;
    }

    FWorldOwner CreateWorld ( Runtime::FEngineBus &InBus )
    {
        TExpected<Runtime::TRuntimeResult<FWorldOwner>, Runtime::EBusError> Created =
            InBus.Request( Topics::World::Create, FWorldDesc{ .MaxActors = 1ULL } );
        LUMEN_CHECK_HAS_VALUE( Created );
        LUMEN_CHECK_HAS_VALUE( *Created );
        return std::move( **Created );
    }

    /** @brief Minimal spatial actor for descriptive-spawn and attachment fixtures. */
    class FRenderSpatialProbeActor final : public TSpatialActor<FRenderSpatialProbeActor>
    {
    public:

        using Messages = TMessageList<>;

        explicit FRenderSpatialProbeActor ( const FActorContext &InContext ) noexcept : TSpatialActor( InContext )
        {
            /* */
        }
    };

    /** @brief World with render extraction enabled and a caller-chosen authored mesh capacity. */
    FWorldOwner CreateRenderWorld ( Runtime::FEngineBus &InBus, const USize InMeshCapacity )
    {
        FWorldDesc Desc;
        Desc.MaxActors = 8ULL;
        Desc.Rendering.Emplace( FWorldRenderDesc{
            .TransformCapacity = 8ULL, .MeshCapacity = InMeshCapacity, .CameraCapacity = 2ULL, .LightCapacity = 2ULL } );
        TExpected<Runtime::TRuntimeResult<FWorldOwner>, Runtime::EBusError> Created =
            InBus.Request( Topics::World::Create, Desc );
        LUMEN_CHECK_HAS_VALUE( Created );
        LUMEN_CHECK_HAS_VALUE( *Created );
        return std::move( **Created );
    }

    FGeometryDesc MakeGeometry () noexcept
    {
        static constexpr Maths::FVec3f Positions[] = {
            Maths::FVec3f( 0.0F, 0.62F, 0.0F ),
            Maths::FVec3f( -0.62F, -0.45F, 0.0F ),
            Maths::FVec3f( 0.62F, -0.45F, 0.0F ),
        };
        static constexpr UInt32 Indices[] = { 0U, 1U, 2U };
        return {
            .Positions = { Positions },
            .Indices   = { Indices },
        };
    }

    /** @brief The malformed counterpart: indices reference positions that do not exist. */
    FGeometryDesc MakeInvalidGeometry () noexcept
    {
        static constexpr UInt32 Indices[] = { 0U, 1U, 2U };
        return {
            .Positions = {},
            .Indices   = { Indices },
        };
    }

    FRenderSessionDesc MakeSessionDesc ( const FWorldOwner &InWorld ) noexcept
    {
        /**
         * INFO: Capacities are derived/configured engine-side now: proxy capacity from the
         *       world's mesh capacity, asset capacity from FRenderingConfig (default 64).
         */
        return { .World = InWorld };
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
    static_assert( std::is_copy_constructible_v<FGeometryHandle> );
    static_assert( std::is_copy_assignable_v<FGeometryHandle> );
    static_assert( std::is_nothrow_destructible_v<FGeometryHandle> );
    static_assert( std::is_copy_constructible_v<FMaterialHandle> );
    static_assert( std::is_copy_assignable_v<FMaterialHandle> );
    static_assert( std::is_nothrow_destructible_v<FMaterialHandle> );

    TExpected<FOpenSessionResult, Runtime::EBusError> RequestOpenSession ( FRendererServiceFixture &InFixture,
                                                                           const FWorldOwner &InWorld )
    {
        return InFixture.Bus.Request( Topics::Renderer::OpenSession, MakeSessionDesc( InWorld ) );
    }

    FRenderSession OpenSession ( FRendererServiceFixture &InFixture, const FWorldOwner &InWorld )
    {
        auto Opened = RequestOpenSession( InFixture, InWorld );
        LUMEN_CHECK_HAS_VALUE( Opened );
        LUMEN_CHECK_HAS_VALUE( *Opened );
        return std::move( **Opened );
    }

    /** @brief Counts published asset failures for dynamic creation assertions. */
    struct FAssetFailureRecorder final
    {
        Int32 Count = 0;

        void Receive ( const FRenderAssetFailure & ) noexcept
        {
            ++Count;
        }
    };

    /** @brief Creates one valid geometry and returns its lease. */
    FGeometryHandle CreateGeometry ( FRendererServiceFixture &InFixture )
    {
        auto Created = InFixture.Bus.Request( Topics::Renderer::CreateGeometry, MakeGeometry() );
        LUMEN_CHECK_HAS_VALUE( Created );
        LUMEN_CHECK_HAS_VALUE( *Created );
        return std::move( **Created );
    }
} // namespace

LUMEN_TEST( RendererAssetService, CreatesGeometryWithMonotonicEngineIds )
{
    /**
     * INFO: Identifiers are allocated by the engine, monotonically, per kind: the first two
     *       geometries receive 1 and 2 regardless of anything the client asked for, and a
     *       lease copy keeps the asset valid after the original handle is released.
     */

    FRendererServiceFixture Fixture;

    FGeometryHandle First  = CreateGeometry( Fixture );
    FGeometryHandle Second = CreateGeometry( Fixture );
    LUMEN_CHECK_TRUE( First.IsValid() );
    LUMEN_CHECK_TRUE( Second.IsValid() );
    LUMEN_CHECK_EQ( First.GetId(), FRenderGeometryId{ 1ULL } );
    LUMEN_CHECK_EQ( Second.GetId(), FRenderGeometryId{ 2ULL } );

    FGeometryHandle Copy = First;
    First.Reset();
    LUMEN_CHECK_FALSE( First.IsValid() );
    LUMEN_CHECK_EQ( First.GetId(), FRenderGeometryId{} );
    LUMEN_CHECK_TRUE( Copy.IsValid() );
    LUMEN_CHECK_EQ( Copy.GetId(), FRenderGeometryId{ 1ULL } );
}

LUMEN_TEST( RendererAssetService, InvalidGeometryIsRejectedBeforeAllocation )
{
    /**
     * INFO: Validation is synchronous at creation: a malformed descriptor fails the request
     *       itself, consumes no identifier, and does not poison the registry: the next valid
     *       creation still receives identifier 1 and opens normally.
     */

    FRendererServiceFixture Fixture;
    FWorldOwner World = CreateWorld( Fixture.Bus );

    const TExpected<FCreateGeometryResult, Runtime::EBusError> Rejected =
        Fixture.Bus.Request( Topics::Renderer::CreateGeometry, MakeInvalidGeometry() );
    LUMEN_CHECK_HAS_VALUE( Rejected );
    LUMEN_CHECK_HAS_ERROR( *Rejected );
    LUMEN_CHECK_EQ( ( *Rejected ).Error().Code, ERendererError::InvalidDesc );

    FGeometryHandle Geometry = CreateGeometry( Fixture );
    LUMEN_CHECK_EQ( Geometry.GetId(), FRenderGeometryId{ 1ULL } );

    FRenderSession Session = OpenSession( Fixture, World );
    LUMEN_CHECK_TRUE( Session.IsActive() );
}

LUMEN_TEST( RendererAssetService, RejectedOpenRetainsRegistryForRetry )
{
    /**
     * INFO: A rejected open (a world with rendering extraction disabled derives a zero proxy
     *       capacity) retains the CPU registry: opening against an enabled world replays the
     *       same live geometry.
     */

    FRendererServiceFixture Fixture;
    FGeometryHandle Geometry = CreateGeometry( Fixture );

    FWorldDesc DisabledDesc;
    DisabledDesc.Rendering.Reset();
    TExpected<Runtime::TRuntimeResult<FWorldOwner>, Runtime::EBusError> CreatedDisabled =
        Fixture.Bus.Request( Topics::World::Create, DisabledDesc );
    LUMEN_CHECK_HAS_VALUE( CreatedDisabled );
    LUMEN_CHECK_HAS_VALUE( *CreatedDisabled );
    FWorldOwner DisabledWorld = std::move( **CreatedDisabled );

    const TExpected<FOpenSessionResult, Runtime::EBusError> Opened =
        Fixture.Bus.Request( Topics::Renderer::OpenSession, MakeSessionDesc( DisabledWorld ) );

    LUMEN_CHECK_HAS_VALUE( Opened );
    LUMEN_CHECK_HAS_ERROR( *Opened );
    LUMEN_CHECK_EQ( ( *Opened ).Error().Code, ERendererError::InvalidDesc );
    LUMEN_CHECK_TRUE( ( *Opened ).Error().Message.find( "mesh capacity" ) != FString::npos );
    LUMEN_CHECK_TRUE( Geometry.IsValid() );

    FWorldOwner World      = CreateWorld( Fixture.Bus );
    FRenderSession Session = OpenSession( Fixture, World );
    LUMEN_CHECK_TRUE( Session.IsActive() );
}

LUMEN_TEST( RendererAssetService, ZeroAssetCapacityConfigFailsOpen )
{
    /**
     * INFO: The asset capacity is configuration now: a zero Rendering.AssetCapacity is rejected
     *       at the provider frontier naming the field, not inside renderer start.
     */

    FRendererServiceFixture Fixture;
    Fixture.Config.RenderingConfig.AssetCapacity = 0ULL;
    FWorldOwner World                            = CreateWorld( Fixture.Bus );
    FGeometryHandle Geometry                     = CreateGeometry( Fixture );

    const TExpected<FOpenSessionResult, Runtime::EBusError> Opened =
        Fixture.Bus.Request( Topics::Renderer::OpenSession, MakeSessionDesc( World ) );

    LUMEN_CHECK_HAS_VALUE( Opened );
    LUMEN_CHECK_HAS_ERROR( *Opened );
    LUMEN_CHECK_EQ( ( *Opened ).Error().Code, ERendererError::InvalidDesc );
    LUMEN_CHECK_TRUE( ( *Opened ).Error().Message.find( "AssetCapacity" ) != FString::npos );
    LUMEN_CHECK_TRUE( Geometry.IsValid() );
}

LUMEN_TEST( RendererAssetService, HugeAssetCapacityConfigFailsOpen )
{
    /**
     * INFO: The configured capacity sizes fixed reserves inside noexcept renderer code, so the
     *       provider frontier bounds it like every other construction reserve.
     */

    FRendererServiceFixture Fixture;
    Fixture.Config.RenderingConfig.AssetCapacity = MaxWorldCapacity + 1ULL;
    FWorldOwner World                            = CreateWorld( Fixture.Bus );

    const TExpected<FOpenSessionResult, Runtime::EBusError> Opened =
        Fixture.Bus.Request( Topics::Renderer::OpenSession, MakeSessionDesc( World ) );

    LUMEN_CHECK_HAS_VALUE( Opened );
    LUMEN_CHECK_HAS_ERROR( *Opened );
    LUMEN_CHECK_EQ( ( *Opened ).Error().Code, ERendererError::InvalidDesc );
    LUMEN_CHECK_TRUE( ( *Opened ).Error().Message.find( "AssetCapacity" ) != FString::npos );
}

LUMEN_TEST( RendererAssetService, AssetCapacityOverflowFailsOpenWithAssetId )
{
    /**
     * INFO: The session asset capacity is enforced at replay, naming the overflowing asset;
     *       the CPU registry is retained, and releasing the last lease of the overflowing
     *       asset plus one provider drain makes the same capacity sufficient again.
     */

    FRendererServiceFixture Fixture;
    FWorldOwner World      = CreateWorld( Fixture.Bus );
    FGeometryHandle First  = CreateGeometry( Fixture );
    FGeometryHandle Second = CreateGeometry( Fixture );

    Fixture.Config.RenderingConfig.AssetCapacity                   = 1ULL;
    FRenderSessionDesc Desc                                        = MakeSessionDesc( World );
    const TExpected<FOpenSessionResult, Runtime::EBusError> Opened = Fixture.Bus.Request( Topics::Renderer::OpenSession, Desc );

    LUMEN_CHECK_HAS_VALUE( Opened );
    LUMEN_CHECK_HAS_ERROR( *Opened );
    LUMEN_CHECK_EQ( ( *Opened ).Error().Code, ERendererError::CapacityExceeded );
    LUMEN_CHECK_TRUE( ( *Opened ).Error().Message.find( "asset 2" ) != FString::npos );

    Second.Reset();
    Fixture.Bus.Publish( Topics::Frame::PreRender, Runtime::FBusFrameTick{} );

    const TExpected<FOpenSessionResult, Runtime::EBusError> Reopened = Fixture.Bus.Request( Topics::Renderer::OpenSession, Desc );
    LUMEN_CHECK_HAS_VALUE( Reopened );
    LUMEN_CHECK_HAS_VALUE( *Reopened );
    LUMEN_CHECK_TRUE( ( **Reopened ).IsActive() );
    LUMEN_CHECK_TRUE( First.IsValid() );
}

LUMEN_TEST( RendererAssetService, SessionCapacityAbovePendingDefaultReplaysCompletely )
{
    /**
     * INFO: Pending registration must not be gated by the historical default capacity (64):
     *       a rendering configuration allowing 80 assets replays all 70 live geometries at open.
     */

    FRendererServiceFixture Fixture;
    FWorldOwner World = CreateWorld( Fixture.Bus );

    TVector<FGeometryHandle> Handles;
    Handles.reserve( 70ULL );
    for ( UInt32 Index = 0U; Index < 70U; ++Index )
    {
        Handles.push_back( CreateGeometry( Fixture ) );
    }
    LUMEN_CHECK_EQ( Handles.back().GetId(), FRenderGeometryId{ 70ULL } );

    Fixture.Config.RenderingConfig.AssetCapacity                   = 80ULL;
    FRenderSessionDesc Desc                                        = MakeSessionDesc( World );
    const TExpected<FOpenSessionResult, Runtime::EBusError> Opened = Fixture.Bus.Request( Topics::Renderer::OpenSession, Desc );
    LUMEN_CHECK_HAS_VALUE( Opened );
    LUMEN_CHECK_HAS_VALUE( *Opened );
    LUMEN_CHECK_TRUE( ( **Opened ).IsActive() );
}

LUMEN_TEST( RendererAssetService, CreatesGeometryAfterSessionOpensDynamically )
{
    /**
     * INFO: Assets are session-independent: creating after OpenSession queues an ordered
     *       dynamic creation instead of failing. No AssetFailed event may be published for
     *       a well-formed creation once frames have been flushed.
     */

    FRendererServiceFixture Fixture;
    FWorldOwner World        = CreateWorld( Fixture.Bus );
    FGeometryHandle Geometry = CreateGeometry( Fixture );
    FRenderSession Session   = OpenSession( Fixture, World );
    LUMEN_CHECK_TRUE( Session.IsActive() );

    FAssetFailureRecorder Recorder;
    const FSubscription Subscription = Fixture.Bus.Subscribe<&FAssetFailureRecorder::Receive>(
        Topics::Renderer::AssetFailed, &Recorder, "Test", Runtime::EBusTopicNeed::Optional );
    static_cast<void>( Subscription );

    FGeometryHandle Late = CreateGeometry( Fixture );
    LUMEN_CHECK_TRUE( Late.IsValid() );
    LUMEN_CHECK_EQ( Late.GetId(), FRenderGeometryId{ 2ULL } );

    Fixture.Bus.Publish( Topics::Frame::PreRender, Runtime::FBusFrameTick{} );
    Fixture.Bus.Publish( Topics::Frame::PreRender, Runtime::FBusFrameTick{} );
    LUMEN_CHECK_EQ( Recorder.Count, 0 );
}

LUMEN_TEST( RendererAssetService, ReopenReplaysDynamicallyCreatedAssets )
{
    /**
     * INFO: Each open builds a fresh renderer (hence a fresh device registry), so replaying
     *       dynamically created assets after a close can never collide with the previous
     *       session: the reopen succeeds and the leases stay valid throughout.
     */

    FRendererServiceFixture Fixture;
    FWorldOwner World        = CreateWorld( Fixture.Bus );
    FGeometryHandle Geometry = CreateGeometry( Fixture );
    FRenderSession Session   = OpenSession( Fixture, World );

    FGeometryHandle Late = CreateGeometry( Fixture );
    Fixture.Bus.Publish( Topics::Frame::PreRender, Runtime::FBusFrameTick{} );

    Session.Reset();
    Fixture.Bus.Publish( Topics::Frame::PreRender, Runtime::FBusFrameTick{} );

    FRenderSession Reopened = OpenSession( Fixture, World );
    LUMEN_CHECK_TRUE( Reopened.IsActive() );
    LUMEN_CHECK_TRUE( Geometry.IsValid() );
    LUMEN_CHECK_TRUE( Late.IsValid() );

    Fixture.Bus.Publish( Topics::Frame::PreRender, Runtime::FBusFrameTick{} );
    LUMEN_CHECK_TRUE( Reopened.IsActive() );
}

LUMEN_TEST( RendererAssetService, CreateMaterialValidatesBeforeShaderResolution )
{
    /**
     * INFO: Descriptor validation precedes any shader request: an empty shader name fails
     *       synchronously even with no shader service composed, and a well-formed name
     *       without one fails precisely as a transport (NotRunning) Shader.Load failure.
     */

    FRendererServiceFixture Fixture;

    const TExpected<FCreateMaterialResult, Runtime::EBusError> EmptyName =
        Fixture.Bus.Request( Topics::Renderer::CreateMaterial, FMaterialDesc{ .Shader = "" } );
    LUMEN_CHECK_HAS_VALUE( EmptyName );
    LUMEN_CHECK_HAS_ERROR( *EmptyName );
    LUMEN_CHECK_EQ( ( *EmptyName ).Error().Code, ERendererError::InvalidDesc );

    const TExpected<FCreateMaterialResult, Runtime::EBusError> NoShaderService =
        Fixture.Bus.Request( Topics::Renderer::CreateMaterial, FMaterialDesc{ .Shader = "TriangleGame/Triangle" },
                             Runtime::FBusRequestContext{ .Caller = "Game" } );
    LUMEN_CHECK_HAS_VALUE( NoShaderService );
    LUMEN_CHECK_HAS_ERROR( *NoShaderService );
    LUMEN_CHECK_EQ( ( *NoShaderService ).Error().Code, ERendererError::NotRunning );
    LUMEN_CHECK_TRUE( ( *NoShaderService ).Error().Message.find( "Shader.Load" ) != FString::npos );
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

    /**
     * INFO: Assets are session-independent: creation succeeds while the close is pending;
     *       the lease is retained by the CPU registry and replays into the next session.
     */

    const auto LateGeometry = Fixture.Bus.Request( Topics::Renderer::CreateGeometry, MakeGeometry() );
    LUMEN_CHECK_HAS_VALUE( LateGeometry );
    LUMEN_CHECK_HAS_VALUE( *LateGeometry );
    LUMEN_CHECK_TRUE( ( **LateGeometry ).IsValid() );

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

    const auto LateGeometry = Fixture.Bus.Request( Topics::Renderer::CreateGeometry, MakeGeometry() );
    LUMEN_CHECK_HAS_VALUE( LateGeometry );
    LUMEN_CHECK_HAS_VALUE( *LateGeometry );
    LUMEN_CHECK_TRUE( ( **LateGeometry ).IsValid() );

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

LUMEN_TEST( RendererMeshAttachment, WorldRetainsLeaseAfterCallerRelease )
{
    /**
     * INFO: The descriptive spawn transfers retention to the world: after the caller releases its
     *       handle, the attached geometry still counts as live at session replay, so a capacity-one
     *       session holding one further caller-retained geometry is refused naming the overflow.
     *       The world snapshot carries the mesh the whole time.
     */

    FRendererServiceFixture Fixture;
    FWorldOwner World                  = CreateRenderWorld( Fixture.Bus, 1ULL );
    FGeometryHandle Attached           = CreateGeometry( Fixture );
    const FRenderGeometryId AttachedId = Attached.GetId();
    FGeometryHandle Kept               = CreateGeometry( Fixture );

    const auto Spawned = World.Spawn<FRenderSpatialProbeActor>(
        FSpawnDesc{ .Mesh = TOptional<FMeshAttachment>{ FMeshAttachment{ .Geometry = Attached } } } );
    LUMEN_CHECK_HAS_VALUE( Spawned );
    const FActorId ActorId = Spawned->GetId();

    Attached.Reset();

    Fixture.Config.RenderingConfig.AssetCapacity                   = 1ULL;
    FRenderSessionDesc Desc                                        = MakeSessionDesc( World );
    const TExpected<FOpenSessionResult, Runtime::EBusError> Opened = Fixture.Bus.Request( Topics::Renderer::OpenSession, Desc );
    LUMEN_CHECK_HAS_VALUE( Opened );
    LUMEN_CHECK_HAS_ERROR( *Opened );
    LUMEN_CHECK_EQ( ( *Opened ).Error().Code, ERendererError::CapacityExceeded );
    LUMEN_CHECK_TRUE( Kept.IsValid() );

    Fixture.Bus.Publish( Topics::Frame::Update, Runtime::FBusFrameTick{} );
    FWorld *const WorldPtr = Runtime::Internal::FWorldServiceTestAccess::GetWorld( World );
    LUMEN_CHECK_TRUE( WorldPtr->SwapRenderSnapshotReadBuffers() );
    const FRenderSnapshotView View = WorldPtr->GetRenderSnapshot();
    LUMEN_CHECK_EQ( View.Meshes.size(), 1ULL );
    LUMEN_CHECK_EQ( View.Meshes[0ULL].GeometryId, AttachedId );
    LUMEN_CHECK_EQ( View.Meshes[0ULL].ProxyId.GetValue(), ActorId );
}

LUMEN_TEST( RendererMeshAttachment, AttachDetachReplaceAndDestroyCleanup )
{
    FRendererServiceFixture Fixture;
    FWorldOwner World  = CreateRenderWorld( Fixture.Bus, 2ULL );
    const auto Spawned = World.Spawn<FRenderSpatialProbeActor>( FSpawnDesc{} );
    LUMEN_CHECK_HAS_VALUE( Spawned );
    const FActorId ActorId         = Spawned->GetId();
    FWorld *const WorldPtr         = Runtime::Internal::FWorldServiceTestAccess::GetWorld( World );
    FGeometryHandle FirstGeometry  = CreateGeometry( Fixture );
    FGeometryHandle SecondGeometry = CreateGeometry( Fixture );

    LUMEN_CHECK_HAS_VALUE( World.AttachMesh( ActorId, FMeshAttachment{ .Geometry = FirstGeometry } ) );
    Fixture.Bus.Publish( Topics::Frame::Update, Runtime::FBusFrameTick{} );
    LUMEN_CHECK_TRUE( WorldPtr->SwapRenderSnapshotReadBuffers() );
    LUMEN_CHECK_EQ( WorldPtr->GetRenderSnapshot().Meshes.size(), 1ULL );
    LUMEN_CHECK_EQ( WorldPtr->GetRenderSnapshot().Meshes[0ULL].GeometryId, FirstGeometry.GetId() );

    /**
     * INFO: Re-attaching replaces the record and its retained handles instead of accumulating.
     */
    LUMEN_CHECK_HAS_VALUE( World.AttachMesh( ActorId, FMeshAttachment{ .Geometry = SecondGeometry } ) );
    LUMEN_CHECK_EQ( WorldPtr->GetAttachedMeshCount(), 1ULL );

    const auto UnknownAttach = World.AttachMesh( InvalidActorId, FMeshAttachment{ .Geometry = FirstGeometry } );
    LUMEN_CHECK_TRUE( not UnknownAttach and UnknownAttach.Error() == EWorldRenderContentError::UnknownActor );
    const auto InvalidAttach = World.AttachMesh( ActorId, FMeshAttachment{} );
    LUMEN_CHECK_TRUE( not InvalidAttach and InvalidAttach.Error() == EWorldRenderContentError::InvalidGeometry );

    LUMEN_CHECK_HAS_VALUE( World.DetachMesh( ActorId ) );
    Fixture.Bus.Publish( Topics::Frame::Update, Runtime::FBusFrameTick{} );
    LUMEN_CHECK_TRUE( WorldPtr->SwapRenderSnapshotReadBuffers() );
    LUMEN_CHECK_EQ( WorldPtr->GetRenderSnapshot().Meshes.size(), 0ULL );

    /**
     * INFO: Destroying the actor removes the snapshot record; the tick-end purge releases the lease.
     */
    LUMEN_CHECK_HAS_VALUE( World.AttachMesh( ActorId, FMeshAttachment{ .Geometry = FirstGeometry } ) );
    LUMEN_CHECK_HAS_VALUE( WorldPtr->DestroyActor( ActorId ) );
    Fixture.Bus.Publish( Topics::Frame::Update, Runtime::FBusFrameTick{} );
    LUMEN_CHECK_TRUE( WorldPtr->SwapRenderSnapshotReadBuffers() );
    LUMEN_CHECK_EQ( WorldPtr->GetRenderSnapshot().Meshes.size(), 0ULL );
    const auto DeadDetach = World.DetachMesh( ActorId );
    LUMEN_CHECK_TRUE( not DeadDetach and DeadDetach.Error() == EWorldRenderContentError::UnknownActor );
}

LUMEN_TEST( RendererMeshAttachment, SpawnCapacityPrecheckLeavesNoPartialMesh )
{
    FRendererServiceFixture Fixture;
    FWorldOwner World     = CreateRenderWorld( Fixture.Bus, 1ULL );
    FGeometryHandle First = CreateGeometry( Fixture );
    FGeometryHandle Second;

    const auto FirstSpawn = World.Spawn<FRenderSpatialProbeActor>(
        FSpawnDesc{ .Mesh = TOptional<FMeshAttachment>{ FMeshAttachment{ .Geometry = First } } } );
    LUMEN_CHECK_HAS_VALUE( FirstSpawn );

    Second              = CreateGeometry( Fixture );
    const auto Overflow = World.Spawn<FRenderSpatialProbeActor>(
        FSpawnDesc{ .Mesh = TOptional<FMeshAttachment>{ FMeshAttachment{ .Geometry = Second } } } );
    LUMEN_CHECK_TRUE( not Overflow and Overflow.Error() == EActorSpawnError::MeshCapacityExceeded );
    LUMEN_CHECK_EQ( Runtime::Internal::FWorldServiceTestAccess::GetWorld( World )->GetAttachedMeshCount(), 1ULL );

    Fixture.Bus.Publish( Topics::Frame::Update, Runtime::FBusFrameTick{} );
    FWorld *const WorldPtr = Runtime::Internal::FWorldServiceTestAccess::GetWorld( World );
    LUMEN_CHECK_TRUE( WorldPtr->SwapRenderSnapshotReadBuffers() );
    LUMEN_CHECK_EQ( WorldPtr->GetRenderSnapshot().Meshes.size(), 1ULL );
    LUMEN_CHECK_EQ( WorldPtr->GetRenderSnapshot().Meshes[0ULL].GeometryId, First.GetId() );
}

LUMEN_TEST( RendererReadback, ConfigPolicyNoneKeepsByteCountZeroWhileHeadlessDefaultReadsBack )
{
    /**
     * INFO: Readback is configuration: an explicit None keeps the byte count at zero across
     *       presented frames, while the WhenHeadless default (the fixture config default)
     *       produces readback bytes in this headless composition.
     */

    struct FStatusRecorder final
    {
        TVector<FRenderFrameStatus> Statuses;

        void Receive ( const FRenderFrameStatus &InStatus ) noexcept
        {
            Statuses.push_back( InStatus );
        }
    };

    {
        FRendererServiceFixture Fixture;
        Fixture.Config.RenderingConfig.Readback = ERenderReadbackPolicy::None;
        FWorldOwner World                       = CreateWorld( Fixture.Bus );
        FRenderSession Session                  = OpenSession( Fixture, World );

        FStatusRecorder Recorder;
        const FSubscription Subscription =
            Fixture.Bus.Subscribe<&FStatusRecorder::Receive>( Topics::Renderer::FrameCompleted, &Recorder, "Test" );
        static_cast<void>( Subscription );

        for ( UInt32 Index = 0U; Index < 3U; ++Index )
        {
            Fixture.Bus.Publish( Topics::Frame::Update, Runtime::FBusFrameTick{} );
            Fixture.Bus.Publish( Topics::Frame::PreRender, Runtime::FBusFrameTick{} );
        }

        LUMEN_CHECK_FALSE( Recorder.Statuses.empty() );
        LUMEN_CHECK_EQ( Recorder.Statuses.back().ReadbackByteCount, 0ULL );
        static_cast<void>( Session );
    }

    {
        FRendererServiceFixture Fixture;
        FWorldOwner World      = CreateWorld( Fixture.Bus );
        FRenderSession Session = OpenSession( Fixture, World );

        FStatusRecorder Recorder;
        const FSubscription Subscription =
            Fixture.Bus.Subscribe<&FStatusRecorder::Receive>( Topics::Renderer::FrameCompleted, &Recorder, "Test" );
        static_cast<void>( Subscription );

        /**
         * INFO: Frame completion runs on the render thread: poll bounded PreRender ticks until
         *       the promoted status reports readback bytes, mirroring the renderer-level wait.
         */
        for ( UInt32 Index = 0U; Index < 200U; ++Index )
        {
            Fixture.Bus.Publish( Topics::Frame::Update, Runtime::FBusFrameTick{} );
            Fixture.Bus.Publish( Topics::Frame::PreRender, Runtime::FBusFrameTick{} );
            HAL::FPlatformTime::Sleep( 0.001 );
            if ( not Recorder.Statuses.empty() and Recorder.Statuses.back().ReadbackByteCount > 0ULL )
            {
                break;
            }
        }

        LUMEN_CHECK_FALSE( Recorder.Statuses.empty() );
        LUMEN_CHECK_TRUE( Recorder.Statuses.back().ReadbackByteCount > 0ULL );
        static_cast<void>( Session );
    }
}

LUMEN_TEST( RendererAssetService, MaterialDescriptorEnforcesShaderSurfaceXor )
{
    const FMaterialDesc Neither;
    LUMEN_CHECK_HAS_ERROR( Neither.Validate() );
    LUMEN_CHECK( Neither.Validate().Error().Message.find( "exactly one" ) != FString::npos );

    const FMaterialDesc Both{ .Shader = "TriangleGame/Triangle", .Surface = TOptional<FSurfaceDesc>{ FSurfaceDesc{} } };
    LUMEN_CHECK_HAS_ERROR( Both.Validate() );

    const FMaterialDesc BadSurface{ .Shader = {}, .Surface = TOptional<FSurfaceDesc>{ FSurfaceDesc{ .IOR = 0.5F } } };
    LUMEN_CHECK_HAS_ERROR( BadSurface.Validate() );

    const FMaterialDesc ShaderBacked{ .Shader = "TriangleGame/Triangle" };
    LUMEN_CHECK_HAS_VALUE( ShaderBacked.Validate() );

    const FMaterialDesc SurfaceOnly{ .Shader = {}, .Surface = TOptional<FSurfaceDesc>{ FSurfaceDesc{} } };
    LUMEN_CHECK_HAS_VALUE( SurfaceOnly.Validate() );
}

LUMEN_TEST( RendererAssetService, SurfaceMaterialNeedsNoShaderService )
{
    /**
     * INFO: The data-only surface path skips shader resolution entirely: with no Shader provider
     *       composed, a surface material still creates a lease with a fresh material id.
     */

    FRendererServiceFixture Fixture;
    const TExpected<FCreateMaterialResult, Runtime::EBusError> Created = Fixture.Bus.Request(
        Topics::Renderer::CreateMaterial,
        FMaterialDesc{ .Shader = {}, .Surface = TOptional<FSurfaceDesc>{ FSurfaceDesc{ .Roughness = 0.25F } } } );
    LUMEN_CHECK_HAS_VALUE( Created );
    LUMEN_CHECK_HAS_VALUE( *Created );
    LUMEN_CHECK_TRUE( ( *Created )->IsValid() );
}

LUMEN_TEST( FRenderSessionDesc, ValidatesTechniqueAndIntegratorBudgetAtTheRuntimeFrontier )
{
    FRenderSessionDesc Desc;
    LUMEN_CHECK_HAS_VALUE( Desc.Validate() );

    Desc.Technique   = ERenderTechnique::PathTracing;
    Desc.PathTracing = FPathTracingDesc{ .MaxBounces = 0U };
    LUMEN_CHECK_HAS_ERROR( Desc.Validate() );
    LUMEN_CHECK_EQ( Desc.Validate().Error().Code, ERendererError::InvalidDesc );

    Desc.PathTracing = FPathTracingDesc{ .MaxBounces = 32U };
    LUMEN_CHECK_HAS_VALUE( Desc.Validate() );

    Desc.Technique = static_cast<ERenderTechnique>( 255 );
    LUMEN_CHECK_HAS_ERROR( Desc.Validate() );
}

LUMEN_TEST( RendererPrimitives, CreatesEveryShapeWithMonotonicIds )
{
    FRendererServiceFixture Fixture;

    const FPrimitiveDesc Descs[] = {
        FPrimitiveDesc{ .Shape = EPrimitiveShape::Plane, .Size = { 40.0F, 0.0F, 40.0F } },
        FPrimitiveDesc{ .Shape = EPrimitiveShape::Box, .Size = { 1.0F, 2.0F, 3.0F } },
        FPrimitiveDesc{ .Shape = EPrimitiveShape::Sphere, .Size = { 1.0F, 1.0F, 1.0F } },
        FPrimitiveDesc{ .Shape = EPrimitiveShape::Cylinder, .Size = { 1.0F, 2.0F, 1.0F } },
    };

    UInt64 ExpectedId = 1ULL;
    for ( const FPrimitiveDesc &Desc : Descs )
    {
        auto Created = Fixture.Bus.Request( Topics::Renderer::CreatePrimitive, Desc );
        LUMEN_CHECK_HAS_VALUE( Created );
        LUMEN_CHECK_HAS_VALUE( *Created );
        LUMEN_CHECK_EQ( ( *Created )->GetId(), FRenderGeometryId{ ExpectedId } );
        ++ExpectedId;
    }
}

LUMEN_TEST( RendererPrimitives, IdenticalDescriptorReturnsMemoizedLease )
{
    FRendererServiceFixture Fixture;

    auto First = Fixture.Bus.Request( Topics::Renderer::CreatePrimitive,
                                      FPrimitiveDesc{ .Shape = EPrimitiveShape::Sphere, .Size = { 1.0F, 1.0F, 1.0F } } );
    LUMEN_CHECK_HAS_VALUE( First );
    LUMEN_CHECK_HAS_VALUE( *First );

    /* Same descriptor: same lease, and no registry identifier is consumed. */
    auto Duplicate = Fixture.Bus.Request( Topics::Renderer::CreatePrimitive,
                                          FPrimitiveDesc{ .Shape = EPrimitiveShape::Sphere, .Size = { 1.0F, 1.0F, 1.0F } } );
    LUMEN_CHECK_HAS_VALUE( Duplicate );
    LUMEN_CHECK_HAS_VALUE( *Duplicate );
    LUMEN_CHECK_EQ( ( *Duplicate )->GetId(), ( *First )->GetId() );

    auto Next = Fixture.Bus.Request( Topics::Renderer::CreatePrimitive,
                                     FPrimitiveDesc{ .Shape = EPrimitiveShape::Sphere, .Size = { 2.0F, 1.0F, 1.0F } } );
    LUMEN_CHECK_HAS_VALUE( Next );
    LUMEN_CHECK_HAS_VALUE( *Next );
    LUMEN_CHECK_EQ( ( *Next )->GetId(), FRenderGeometryId{ ( *First )->GetId().GetValue() + 1ULL } );
}

LUMEN_TEST( RendererPrimitives, InvalidDescriptorIsRejectedWithoutConsumingIdentifier )
{
    FRendererServiceFixture Fixture;

    const FPrimitiveDesc BadShape{ .Shape = static_cast<EPrimitiveShape>( 255 ) };
    auto Rejected = Fixture.Bus.Request( Topics::Renderer::CreatePrimitive, BadShape );
    LUMEN_CHECK_HAS_VALUE( Rejected );
    LUMEN_CHECK_HAS_ERROR( *Rejected );
    LUMEN_CHECK_EQ( ( *Rejected ).Error().Code, ERendererError::InvalidDesc );

    const FPrimitiveDesc Negative{ .Shape = EPrimitiveShape::Sphere, .Size = { -1.0F, 1.0F, 1.0F } };
    auto NegativeResult = Fixture.Bus.Request( Topics::Renderer::CreatePrimitive, Negative );
    LUMEN_CHECK_HAS_VALUE( NegativeResult );
    LUMEN_CHECK_HAS_ERROR( *NegativeResult );

    const FPrimitiveDesc Huge{ .Shape = EPrimitiveShape::Sphere, .Size = { 1.0e30F, 1.0F, 1.0F } };
    auto HugeResult = Fixture.Bus.Request( Topics::Renderer::CreatePrimitive, Huge );
    LUMEN_CHECK_HAS_VALUE( HugeResult );
    LUMEN_CHECK_HAS_ERROR( *HugeResult );

    const FPrimitiveDesc FlatPlane{ .Shape = EPrimitiveShape::Plane, .Size = { 1.0F, 0.0F, 0.0F } };
    auto FlatPlaneResult = Fixture.Bus.Request( Topics::Renderer::CreatePrimitive, FlatPlane );
    LUMEN_CHECK_HAS_VALUE( FlatPlaneResult );
    LUMEN_CHECK_HAS_ERROR( *FlatPlaneResult );

    /* Rejections consumed nothing: the first valid primitive still receives identifier 1. */
    auto Created = Fixture.Bus.Request( Topics::Renderer::CreatePrimitive,
                                        FPrimitiveDesc{ .Shape = EPrimitiveShape::Sphere, .Size = { 1.0F, 1.0F, 1.0F } } );
    LUMEN_CHECK_HAS_VALUE( Created );
    LUMEN_CHECK_HAS_VALUE( *Created );
    LUMEN_CHECK_EQ( ( *Created )->GetId(), FRenderGeometryId{ 1ULL } );
}

LUMEN_TEST( RendererPrimitives, CacheBeyondCapIsNotMemoized )
{
    FRendererServiceFixture Fixture;

    FRenderGeometryId FirstId;
    FRenderGeometryId OverflowId;
    for ( UInt32 Index = 0U; Index < 300U; ++Index )
    {
        const Float32 Scale = 1.0F + static_cast<Float32>( Index ) * 0.01F;
        auto Created = Fixture.Bus.Request( Topics::Renderer::CreatePrimitive,
                                            FPrimitiveDesc{ .Shape = EPrimitiveShape::Sphere, .Size = { Scale, Scale, Scale } } );
        LUMEN_CHECK_HAS_VALUE( Created );
        LUMEN_CHECK_HAS_VALUE( *Created );
        if ( Index == 0U )
        {
            FirstId = ( *Created )->GetId();
        }
        if ( Index == 256U )
        {
            OverflowId = ( *Created )->GetId();
        }
    }

    /* Inside the cap (first 256), the descriptor is memoized. */
    auto Cached = Fixture.Bus.Request( Topics::Renderer::CreatePrimitive,
                                       FPrimitiveDesc{ .Shape = EPrimitiveShape::Sphere, .Size = { 1.0F, 1.0F, 1.0F } } );
    LUMEN_CHECK_HAS_VALUE( Cached );
    LUMEN_CHECK_HAS_VALUE( *Cached );
    LUMEN_CHECK_EQ( ( *Cached )->GetId(), FirstId );

    /* Past the cap, the same descriptor creates a fresh uncached lease. */
    const Float32 OverflowScale = 1.0F + 256.0F * 0.01F;
    auto Overflow               = Fixture.Bus.Request(
        Topics::Renderer::CreatePrimitive,
        FPrimitiveDesc{ .Shape = EPrimitiveShape::Sphere, .Size = { OverflowScale, OverflowScale, OverflowScale } } );
    LUMEN_CHECK_HAS_VALUE( Overflow );
    LUMEN_CHECK_HAS_VALUE( *Overflow );
    LUMEN_CHECK_NOT_EQ( ( *Overflow )->GetId(), OverflowId );
}

LUMEN_TEST( RendererPrimitives, CreatedAfterSessionOpenQueuesDynamically )
{
    FRendererServiceFixture Fixture;
    FWorldOwner World      = CreateRenderWorld( Fixture.Bus, 8ULL );
    FRenderSession Session = OpenSession( Fixture, World );

    auto Created = Fixture.Bus.Request( Topics::Renderer::CreatePrimitive,
                                        FPrimitiveDesc{ .Shape = EPrimitiveShape::Sphere, .Size = { 1.0F, 1.0F, 1.0F } } );
    LUMEN_CHECK_HAS_VALUE( Created );
    LUMEN_CHECK_HAS_VALUE( *Created );
    LUMEN_CHECK_TRUE( ( *Created )->IsValid() );
    static_cast<void>( Session );
}

LUMEN_TEST( RendererTechnique, PathTracingOpenWithoutShaderProviderFailsByName )
{
    FRendererServiceFixture Fixture;
    FWorldOwner World = CreateRenderWorld( Fixture.Bus, 8ULL );

    FRenderSessionDesc Desc = MakeSessionDesc( World );
    Desc.Technique          = ERenderTechnique::PathTracing;
    Desc.PathTracing        = FPathTracingDesc{ .MaxBounces = 8U };

    auto Opened = Fixture.Bus.Request( Topics::Renderer::OpenSession, Desc );
    LUMEN_CHECK_HAS_VALUE( Opened );
    LUMEN_CHECK_HAS_ERROR( *Opened );
    LUMEN_CHECK_EQ( ( *Opened ).Error().Code, ERendererError::ShaderFailed );
}

LUMEN_TEST( RendererTechnique, PathTracingOpenWithEmptyShaderRootsFailsByName )
{
    Runtime::FEngineConfig Config = MakeConfig();
    Runtime::FEngineBus Bus;
    Runtime::FEngineWorldModule WorldModule{ Bus };
    Runtime::FEngineShaderModule::FConfig ShaderConfig;
    ShaderConfig.SearchRoots = { "definitely-not-a-real-resource-root" };
    Runtime::FEngineShaderModule ShaderModule{ Bus, std::move( ShaderConfig ) };
    Runtime::FEngineRendererModule RendererModule{ Bus, Config, nullptr, &ShaderModule };

    LUMEN_CHECK_HAS_VALUE( WorldModule.OnStart() );
    LUMEN_CHECK_HAS_VALUE( ShaderModule.OnStart() );
    LUMEN_CHECK_HAS_VALUE( RendererModule.OnStart() );
    Bus.Advertise( Topics::Frame::Update, "Test" );
    Bus.Advertise( Topics::Frame::PreRender, "Test" );

    FWorldOwner World       = CreateRenderWorld( Bus, 8ULL );
    FRenderSessionDesc Desc = MakeSessionDesc( World );
    Desc.Technique          = ERenderTechnique::PathTracing;
    Desc.PathTracing        = FPathTracingDesc{ .MaxBounces = 8U };

    auto Opened = Bus.Request( Topics::Renderer::OpenSession, Desc );
    LUMEN_CHECK_HAS_VALUE( Opened );
    LUMEN_CHECK_HAS_ERROR( *Opened );
    LUMEN_CHECK_EQ( ( *Opened ).Error().Code, ERendererError::ShaderFailed );
}

LUMEN_TEST( RendererTechnique, EnvironmentPullAndDriveReachAnOpenSession )
{
    /**
     * INFO: Wiring smoke test: an environment created before the open is pulled at open time,
     *       and later publications cross the bus handler into the session. The renderer-side
     *       effect (accumulation reset) is covered by the Renderer suite; here the full path
     *       (create -> pull -> drive/tick -> publish -> forward) must simply work end to end.
     */
    Runtime::FEngineConfig Config = MakeConfig();
    Runtime::FEngineBus Bus;
    Runtime::FEngineWorldModule WorldModule{ Bus };
    Runtime::FEngineEnvironmentModule EnvironmentModule{ Bus };
    Runtime::FEngineRendererModule RendererModule{ Bus, Config, &EnvironmentModule, nullptr };

    LUMEN_CHECK_HAS_VALUE( WorldModule.OnStart() );
    LUMEN_CHECK_HAS_VALUE( EnvironmentModule.OnStart() );
    LUMEN_CHECK_HAS_VALUE( RendererModule.OnStart() );
    Bus.Advertise( Topics::Frame::Update, "Test" );
    Bus.Advertise( Topics::Frame::PreRender, "Test" );

    FWorldOwner World = CreateRenderWorld( Bus, 8ULL );

    auto Created = Bus.Request( Topics::Environment::Create, FEnvironmentDesc{ .World = World } );
    LUMEN_CHECK_HAS_VALUE( Created );
    LUMEN_CHECK_HAS_VALUE( *Created );
    const FEnvironmentHandle Environment = **Created;

    auto Opened = Bus.Request( Topics::Renderer::OpenSession, MakeSessionDesc( World ) );
    LUMEN_CHECK_HAS_VALUE( Opened );
    LUMEN_CHECK_HAS_VALUE( *Opened );
    LUMEN_CHECK_TRUE( ( *Opened )->IsActive() );

    Bus.Send( Topics::Environment::Drive,
              FEnvironmentDriveRequest{ .Target = FEnvironmentRef{ Environment }, .TimeRateHoursPerSecond = 1.0F } );
    Bus.Publish( Topics::Frame::Update, Runtime::FBusFrameTick{ .DeltaSeconds = 1.0 } );
    Bus.Publish( Topics::Frame::PreRender, Runtime::FBusFrameTick{} );

    LUMEN_CHECK_TRUE( ( *Opened )->IsActive() );
}

} // namespace Lumen
