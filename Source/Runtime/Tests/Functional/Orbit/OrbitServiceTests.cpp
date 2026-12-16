/**
 * @file OrbitServiceTests.cpp
 * @brief Functional tests for the engine orbit camera provider.
 */

#include <Algo/Equal.hpp>
#include <Camera/CameraRegistry.hpp>
#include <Engine/Modules/EngineOrbitModule.hpp>
#include <Engine/Modules/EngineWorldModule.hpp>
#include <Maths/Matrix.hpp>
#include <Maths/Vec.hpp>
#include <Services/WorldServiceTestAccess.hpp>
#include <Templates/Vector.hpp>
#include <Tests/UnitTest.hpp>

namespace Lumen
{

namespace
{
    FWorldDesc MakeWorldDesc () noexcept
    {
        FWorldDesc Desc;
        Desc.MaxActors = 4ULL;
        Desc.Rendering.Emplace(
            FWorldRenderDesc{ .TransformCapacity = 8ULL, .MeshCapacity = 8ULL, .CameraCapacity = 4ULL, .LightCapacity = 8ULL } );
        return Desc;
    }

    FOrbitDesc MakeOrbitDesc ( const FWorldHandle &InWorld ) noexcept
    {
        return FOrbitDesc{
            .World        = InWorld,
            .InitialState = FOrbitCameraState{ .Distance = 4.0F, .Target = Maths::FVec3f( 0.0F, 0.0F, 0.0F ) },
        };
    }

    FWorldOwner CreateWorld ( Runtime::FEngineBus &InBus )
    {
        TExpected<Runtime::TRuntimeResult<FWorldOwner>, Runtime::EBusError> Created =
            InBus.Request( Topics::World::Create, MakeWorldDesc() );
        LUMEN_CHECK_HAS_VALUE( Created );
        LUMEN_CHECK_HAS_VALUE( *Created );
        return std::move( **Created );
    }

    Runtime::TRuntimeResult<FOrbitHandle> RequestCreate ( Runtime::FEngineBus &InBus, const FWorldHandle &InWorld )
    {
        TExpected<Runtime::TRuntimeResult<FOrbitHandle>, Runtime::EBusError> Reply =
            InBus.Request( Topics::Orbit::Create, MakeOrbitDesc( InWorld ) );
        LUMEN_CHECK_HAS_VALUE( Reply );
        return *Reply;
    }

    Bool MatricesEqual ( const Maths::FMat4x4f &InLeft, const Maths::FMat4x4f &InRight ) noexcept
    {
        return Algo::Equal( Maths::AsBytes( InLeft ), Maths::AsBytes( InRight ) );
    }

    /**
     * @struct FOrbitFixture
     * @brief One bus with the world and orbit providers and one created orbit instance.
     * @details Member declaration order is destruction order in reverse: the owner closes its
     *          world while both providers are still alive, then the providers detach from the bus.
     */
    struct FOrbitFixture final
    {
        Runtime::FEngineBus Bus;
        Runtime::FEngineConfig Config;
        Runtime::FEngineWorldModule WorldModule{ Bus };
        Runtime::FEngineOrbitModule OrbitModule{ Bus, Config };
        FWorldOwner World;
        FOrbitHandle Orbit;

        explicit FOrbitFixture ( const Float32 InSensitivity )
        {
            Config.InputConfig.MouseSensitivity = InSensitivity;
            LUMEN_CHECK_HAS_VALUE( WorldModule.OnStart() );
            LUMEN_CHECK_HAS_VALUE( OrbitModule.OnStart() );
            Bus.Advertise( Topics::Input::MouseDown, "Test" );
            Bus.Advertise( Topics::Input::MouseUp, "Test" );
            Bus.Advertise( Topics::Input::MouseMove, "Test" );
            Bus.Advertise( Topics::Input::MouseWheel, "Test" );
            Bus.Advertise( Topics::Input::FocusChanged, "Test" );
            Bus.Advertise( Topics::Window::Extent, "Test" );
            Bus.Advertise( Topics::Frame::Update, "Test" );
            Bus.Advertise( Topics::Orbit::Reset, "Test" );

            World                                               = CreateWorld( Bus );
            const Runtime::TRuntimeResult<FOrbitHandle> Created = RequestCreate( Bus, World );
            LUMEN_CHECK_HAS_VALUE( Created );
            Orbit = *Created;
        }

        void Tick () noexcept
        {
            Bus.Publish( Topics::Frame::Update, Runtime::FBusFrameTick{} );
        }

        void PublishMove ( const Int32 InDeltaX, const Int32 InDeltaY ) noexcept
        {
            Bus.Publish( Topics::Input::MouseMove, FInputMouseMove{ .DeltaX = InDeltaX, .DeltaY = InDeltaY } );
        }

        void PublishButton ( const Bool bDown, const EMouseButton::Type InButton ) noexcept
        {
            if ( bDown )
            {
                Bus.Publish( Topics::Input::MouseDown, FInputMouseDown{ .Button = InButton } );
            }
            else
            {
                Bus.Publish( Topics::Input::MouseUp, FInputMouseUp{ .Button = InButton } );
            }
        }

        void Drag ( const Int32 InDeltaX, const Int32 InDeltaY ) noexcept
        {
            PublishButton( true, EMouseButton::Left );
            PublishMove( InDeltaX, InDeltaY );
            PublishButton( false, EMouseButton::Left );
            Tick();
        }

        void SendReset ( const FOrbitHandle &InOrbit ) noexcept
        {
            Bus.Send( Topics::Orbit::Reset, FOrbitResetRequest{ .Target = InOrbit } );
        }

        TVector<FRenderCameraRecord> CameraRecords () const
        {
            TVector<FRenderCameraRecord> Records;
            Runtime::Internal::FWorldServiceTestAccess::GetWorld( World )->GetCameraRegistry().CollectRecords( Records );
            return Records;
        }

        Maths::FMat4x4f ViewAt ( const USize InIndex ) const
        {
            const TVector<FRenderCameraRecord> Records = CameraRecords();
            LUMEN_CHECK_TRUE( InIndex < Records.size() );
            return Records[InIndex].View;
        }

        Maths::FMat4x4f View () const
        {
            return ViewAt( 0ULL );
        }

        Maths::FMat4x4f Projection () const
        {
            const TVector<FRenderCameraRecord> Records = CameraRecords();
            LUMEN_CHECK_EQ( Records.size(), 1ULL );
            return Records[0].Projection;
        }

        USize PendingJournalRecords () const noexcept
        {
            return Runtime::Internal::FWorldServiceTestAccess::GetJournal( World )->GetRecordCount();
        }
    };
    /**
     * @brief Publishes an extent before requesting orbit creation and returns the initial projection.
     */
    Maths::FMat4x4f ProjectionWithExtentSeededBeforeCreate ()
    {
        Runtime::FEngineBus Bus;
        Runtime::FEngineConfig Config;
        Runtime::FEngineWorldModule WorldModule{ Bus };
        Runtime::FEngineOrbitModule OrbitModule{ Bus, Config };
        LUMEN_CHECK_HAS_VALUE( WorldModule.OnStart() );
        LUMEN_CHECK_HAS_VALUE( OrbitModule.OnStart() );
        Bus.Advertise( Topics::Window::Extent, "Test" );

        FWorldOwner World = CreateWorld( Bus );
        Bus.Publish( Topics::Window::Extent, FRenderExtent3D{ .Width = 200U, .Height = 100U, .Depth = 1U } );
        const Runtime::TRuntimeResult<FOrbitHandle> Created = RequestCreate( Bus, World );
        LUMEN_CHECK_HAS_VALUE( Created );

        TVector<FRenderCameraRecord> Records;
        Runtime::Internal::FWorldServiceTestAccess::GetWorld( World )->GetCameraRegistry().CollectRecords( Records );
        LUMEN_CHECK_EQ( Records.size(), 1ULL );
        return Records[0].Projection;
    }
} // namespace

LUMEN_TEST( FEngineOrbitModule_Drag, ScalesDeltasByMouseSensitivity )
{
    /**
     * INFO: Sensitivity 2.0 with half the delta must land exactly where sensitivity 1.0 with the
     *       full delta lands: both paths feed identical arguments into the orbit controller.
     */
    FOrbitFixture Scaled{ 2.0F };
    Scaled.Drag( 10, -5 );
    const Maths::FMat4x4f ScaledView = Scaled.View();

    FOrbitFixture Reference{ 1.0F };
    Reference.Drag( 20, -10 );
    const Maths::FMat4x4f ReferenceView = Reference.View();

    LUMEN_CHECK_TRUE( MatricesEqual( ScaledView, ReferenceView ) );
}

LUMEN_TEST( FEngineOrbitModule_Drag, GatesOnLeftButtonDragOnly )
{
    FOrbitFixture Fixture{ 1.0F };
    const Maths::FMat4x4f InitialView = Fixture.View();

    Fixture.PublishMove( 10, 0 );
    Fixture.Tick();
    LUMEN_CHECK_TRUE( MatricesEqual( Fixture.View(), InitialView ) );

    Fixture.PublishButton( true, EMouseButton::Right );
    Fixture.PublishMove( 10, 0 );
    Fixture.Tick();
    LUMEN_CHECK_TRUE( MatricesEqual( Fixture.View(), InitialView ) );

    Fixture.PublishButton( true, EMouseButton::Left );
    Fixture.PublishMove( 10, 0 );
    Fixture.Tick();
    const Maths::FMat4x4f DraggedView = Fixture.View();
    LUMEN_CHECK_FALSE( MatricesEqual( DraggedView, InitialView ) );

    Fixture.PublishButton( false, EMouseButton::Left );
    Fixture.PublishMove( 10, 0 );
    Fixture.Tick();
    LUMEN_CHECK_TRUE( MatricesEqual( Fixture.View(), DraggedView ) );
}

LUMEN_TEST( FEngineOrbitModule_Drag, FocusLossInterruptsDrag )
{
    /**
     * INFO: A focus loss mid-drag stops forwarding immediately, even without a synthetic
     *       MouseUp reaching this provider.
     */
    FOrbitFixture Fixture{ 1.0F };
    const Maths::FMat4x4f InitialView = Fixture.View();

    Fixture.PublishButton( true, EMouseButton::Left );
    Fixture.Bus.Publish( Topics::Input::FocusChanged, FInputFocusChanged{ .bFocused = false } );
    Fixture.PublishMove( 10, 0 );
    Fixture.Tick();
    LUMEN_CHECK_TRUE( MatricesEqual( Fixture.View(), InitialView ) );
}

LUMEN_TEST( FEngineOrbitModule_Wheel, ZoomsUnscaledByMouseSensitivity )
{
    /**
     * INFO: Wheel steps are intentionally not scaled by mouse sensitivity: the same wheel delta at
     *       sensitivity 2.0 lands exactly where sensitivity 1.0 lands, and both differ from no zoom.
     */
    FOrbitFixture Scaled{ 2.0F };
    const Maths::FMat4x4f ScaledInitialView = Scaled.View();
    Scaled.Bus.Publish( Topics::Input::MouseWheel, FInputMouseWheel{ .Delta = -120 } );
    Scaled.Tick();
    const Maths::FMat4x4f ScaledView = Scaled.View();
    LUMEN_CHECK_FALSE( MatricesEqual( ScaledView, ScaledInitialView ) );

    FOrbitFixture Reference{ 1.0F };
    Reference.Bus.Publish( Topics::Input::MouseWheel, FInputMouseWheel{ .Delta = -120 } );
    Reference.Tick();
    LUMEN_CHECK_TRUE( MatricesEqual( ScaledView, Reference.View() ) );
}

LUMEN_TEST( FEngineOrbitModule_Reset, RestoresInitialPoseAfterDrag )
{
    FOrbitFixture Fixture{ 1.0F };
    const Maths::FMat4x4f InitialView = Fixture.View();

    Fixture.Drag( 10, -5 );
    LUMEN_CHECK_FALSE( MatricesEqual( Fixture.View(), InitialView ) );

    Fixture.SendReset( Fixture.Orbit );
    Fixture.Tick();

    LUMEN_CHECK_TRUE( MatricesEqual( Fixture.View(), InitialView ) );
}

LUMEN_TEST( FEngineOrbitModule_Extent, ResizesAspectOnChangeOnly )
{
    FOrbitFixture Fixture{ 1.0F };
    const Maths::FMat4x4f InitialProjection = Fixture.Projection();

    Fixture.Bus.Publish( Topics::Window::Extent, FRenderExtent3D{ .Width = 200U, .Height = 100U, .Depth = 1U } );
    LUMEN_CHECK_EQ( Fixture.PendingJournalRecords(), 1ULL );
    Fixture.Tick();
    LUMEN_CHECK_FALSE( MatricesEqual( Fixture.Projection(), InitialProjection ) );

    /**
     * INFO: Re-publishing the same aspect must not journal another resize; an invalid extent is ignored.
     */
    Fixture.Bus.Publish( Topics::Window::Extent, FRenderExtent3D{ .Width = 200U, .Height = 100U, .Depth = 1U } );
    LUMEN_CHECK_EQ( Fixture.PendingJournalRecords(), 0ULL );

    Fixture.Bus.Publish( Topics::Window::Extent, FRenderExtent3D{ .Width = 0U, .Height = 0U, .Depth = 0U } );
    LUMEN_CHECK_EQ( Fixture.PendingJournalRecords(), 0ULL );

    Fixture.Bus.Publish( Topics::Window::Extent, FRenderExtent3D{ .Width = 100U, .Height = 100U, .Depth = 1U } );
    LUMEN_CHECK_EQ( Fixture.PendingJournalRecords(), 1ULL );
}

LUMEN_TEST( FEngineOrbitModule_Create, SeedsAspectFromExtentPublishedBeforeCreate )
{
    const Maths::FMat4x4f SeededProjection = ProjectionWithExtentSeededBeforeCreate();

    FOrbitFixture Fixture{ 1.0F };
    const Maths::FMat4x4f InitialProjection = Fixture.Projection();
    LUMEN_CHECK_FALSE( MatricesEqual( SeededProjection, InitialProjection ) );

    Fixture.Bus.Publish( Topics::Window::Extent, FRenderExtent3D{ .Width = 200U, .Height = 100U, .Depth = 1U } );
    Fixture.Tick();
    LUMEN_CHECK_TRUE( MatricesEqual( SeededProjection, Fixture.Projection() ) );
}

LUMEN_TEST( FEngineOrbitModule_Input, IgnoresInputBeforeCreate )
{
    Runtime::FEngineBus Bus;
    Runtime::FEngineConfig Config;
    Runtime::FEngineWorldModule WorldModule{ Bus };
    Runtime::FEngineOrbitModule OrbitModule{ Bus, Config };
    LUMEN_CHECK_HAS_VALUE( WorldModule.OnStart() );
    LUMEN_CHECK_HAS_VALUE( OrbitModule.OnStart() );
    Bus.Advertise( Topics::Input::MouseDown, "Test" );
    Bus.Advertise( Topics::Input::MouseUp, "Test" );
    Bus.Advertise( Topics::Input::MouseMove, "Test" );
    Bus.Advertise( Topics::Input::MouseWheel, "Test" );

    FWorldOwner World = CreateWorld( Bus );
    Bus.Publish( Topics::Input::MouseDown, FInputMouseDown{ .Button = EMouseButton::Left } );
    Bus.Publish( Topics::Input::MouseMove, FInputMouseMove{ .DeltaX = 10, .DeltaY = 0 } );
    Bus.Publish( Topics::Input::MouseWheel, FInputMouseWheel{ .Delta = -120 } );
    LUMEN_CHECK_EQ( Runtime::Internal::FWorldServiceTestAccess::GetJournal( World )->GetRecordCount(), 0ULL );

    /**
     * INFO: The pre-creation button press must not latch drag state either: after a successful
     *       creation, a move without a fresh press still journals nothing.
     */
    const Runtime::TRuntimeResult<FOrbitHandle> Created = RequestCreate( Bus, World );
    LUMEN_CHECK_HAS_VALUE( Created );
    Bus.Publish( Topics::Input::MouseMove, FInputMouseMove{ .DeltaX = 10, .DeltaY = 0 } );
    LUMEN_CHECK_EQ( Runtime::Internal::FWorldServiceTestAccess::GetJournal( World )->GetRecordCount(), 0ULL );
}

LUMEN_TEST( FEngineOrbitModule_Create, FailedCreateIsRetryableAndInstancesCoexist )
{
    Runtime::FEngineBus Bus;
    Runtime::FEngineConfig Config;
    Runtime::FEngineWorldModule WorldModule{ Bus };
    Runtime::FEngineOrbitModule OrbitModule{ Bus, Config };
    LUMEN_CHECK_HAS_VALUE( WorldModule.OnStart() );
    LUMEN_CHECK_HAS_VALUE( OrbitModule.OnStart() );
    Bus.Advertise( Topics::Orbit::Reset, "Test" );
    Bus.Advertise( Topics::Frame::Update, "Test" );

    FWorldOwner World = CreateWorld( Bus );

    /**
     * INFO: A stale reset command (default ref) is a silent no-op, and rejected creations
     *       (null world, owner-closed world) consume nothing: the valid creations below work,
     *       twice: instances coexist instead of the former one-shot latch.
     */
    Bus.Send( Topics::Orbit::Reset, FOrbitResetRequest{} );

    const Runtime::TRuntimeResult<FOrbitHandle> NullWorld = RequestCreate( Bus, FWorldHandle{} );
    LUMEN_CHECK_HAS_ERROR( NullWorld );
    LUMEN_CHECK_EQ( NullWorld.Error().Code, Runtime::ERuntimeErrorCode::InvalidState );

    FWorldOwner ClosedOwner   = CreateWorld( Bus );
    FWorldHandle ClosedHandle = ClosedOwner;
    ClosedOwner.Reset();
    const Runtime::TRuntimeResult<FOrbitHandle> ClosedWorld = RequestCreate( Bus, ClosedHandle );
    LUMEN_CHECK_HAS_ERROR( ClosedWorld );
    LUMEN_CHECK_EQ( ClosedWorld.Error().Code, Runtime::ERuntimeErrorCode::InvalidState );

    const Runtime::TRuntimeResult<FOrbitHandle> First = RequestCreate( Bus, World );
    LUMEN_CHECK_HAS_VALUE( First );
    LUMEN_CHECK_TRUE( ( *First ).IsValid() );
    const Runtime::TRuntimeResult<FOrbitHandle> Second = RequestCreate( Bus, World );
    LUMEN_CHECK_HAS_VALUE( Second );
    LUMEN_CHECK_TRUE( ( *Second ).GetId() != ( *First ).GetId() );

    TVector<FRenderCameraRecord> Records;
    Runtime::Internal::FWorldServiceTestAccess::GetWorld( World )->GetCameraRegistry().CollectRecords( Records );
    LUMEN_CHECK_EQ( Records.size(), 2ULL );
}

LUMEN_TEST( FEngineOrbitModule_Multiple, BroadcastDragReleaseDestroysOnlyReleasedCamera )
{
    FOrbitFixture Fixture{ 1.0F };
    const Runtime::TRuntimeResult<FOrbitHandle> SecondCreated = RequestCreate( Fixture.Bus, Fixture.World );
    LUMEN_CHECK_HAS_VALUE( SecondCreated );
    FOrbitHandle Second = *SecondCreated;

    LUMEN_CHECK_EQ( Fixture.CameraRecords().size(), 2ULL );
    const Maths::FMat4x4f FirstInitial  = Fixture.ViewAt( 0ULL );
    const Maths::FMat4x4f SecondInitial = Fixture.ViewAt( 1ULL );

    Fixture.Drag( 10, -5 );
    LUMEN_CHECK_FALSE( MatricesEqual( Fixture.ViewAt( 0ULL ), FirstInitial ) );
    LUMEN_CHECK_FALSE( MatricesEqual( Fixture.ViewAt( 1ULL ), SecondInitial ) );

    /**
     * INFO: Releasing the first handle marks its instance; the next wheel tick drains it and
     *       destroys only its camera while the world lives. The survivor keeps broadcasting.
     */
    Fixture.Orbit.Reset();
    Fixture.Bus.Publish( Topics::Input::MouseWheel, FInputMouseWheel{ .Delta = 0 } );
    LUMEN_CHECK_EQ( Fixture.CameraRecords().size(), 1ULL );

    const Maths::FMat4x4f SurvivorBefore = Fixture.ViewAt( 0ULL );
    Fixture.Drag( 10, 0 );
    LUMEN_CHECK_FALSE( MatricesEqual( Fixture.ViewAt( 0ULL ), SurvivorBefore ) );
    static_cast<void>( Second );
}

LUMEN_TEST( FEngineOrbitModule_Multiple, TargetedResetRestoresOnlyItsInstance )
{
    FOrbitFixture Fixture{ 1.0F };
    const Runtime::TRuntimeResult<FOrbitHandle> SecondCreated = RequestCreate( Fixture.Bus, Fixture.World );
    LUMEN_CHECK_HAS_VALUE( SecondCreated );

    const Maths::FMat4x4f FirstInitial  = Fixture.ViewAt( 0ULL );
    const Maths::FMat4x4f SecondInitial = Fixture.ViewAt( 1ULL );

    Fixture.Drag( 10, -5 );
    Fixture.SendReset( Fixture.Orbit );
    Fixture.Tick();

    LUMEN_CHECK_TRUE( MatricesEqual( Fixture.ViewAt( 0ULL ), FirstInitial ) );
    LUMEN_CHECK_FALSE( MatricesEqual( Fixture.ViewAt( 1ULL ), SecondInitial ) );
}

LUMEN_TEST( FEngineOrbitModule_Reset, StaleRefAfterReleaseIsNoOp )
{
    FOrbitFixture Fixture{ 1.0F };
    const FOrbitRef StaleRef = Fixture.Orbit;

    Fixture.Orbit.Reset();
    Fixture.Bus.Send( Topics::Orbit::Reset, FOrbitResetRequest{ .Target = StaleRef } );
    Fixture.Bus.Publish( Topics::Input::MouseWheel, FInputMouseWheel{ .Delta = 0 } );

    /**
     * INFO: The released instance drained away with its camera; the stale command changed
     *       nothing and left the world usable.
     */
    LUMEN_CHECK_EQ( Fixture.CameraRecords().size(), 0ULL );
    LUMEN_CHECK_HAS_VALUE( Runtime::Internal::FWorldServiceTestAccess::GetWorld( Fixture.World )->PublishRenderSnapshot() );
}

LUMEN_TEST( FEngineOrbitModule_WorldLifetime, OwnerClosureStopsForwarding )
{
    FOrbitFixture Fixture{ 1.0F };
    Fixture.World.Reset();

    Fixture.PublishButton( true, EMouseButton::Left );
    Fixture.PublishMove( 10, -5 );
    Fixture.PublishButton( false, EMouseButton::Left );
    Fixture.Bus.Publish( Topics::Input::MouseWheel, FInputMouseWheel{ .Delta = -120 } );
    Fixture.Bus.Publish( Topics::Window::Extent, FRenderExtent3D{ .Width = 200U, .Height = 100U, .Depth = 1U } );
    Fixture.SendReset( Fixture.Orbit );

    /**
     * INFO: Every operation above is a no-op against the closed world: reaching this line
     *       without a fault is the assertion (forwarding would journal into dead storage).
     */
    LUMEN_CHECK_FALSE( Fixture.World.IsValid() );
}

LUMEN_TEST( FEngineOrbitModule_Capture, FreezesDragAndWheelUntilReleased )
{
    FOrbitFixture Fixture{ 1.0F };
    Fixture.Bus.Advertise( Topics::Input::CaptureChanged, "Test" );
    const Maths::FMat4x4f InitialView = Fixture.View();

    /**
     * INFO: A drag already under way is interrupted by the capture itself.
     */
    Fixture.PublishButton( true, EMouseButton::Left );
    Fixture.Bus.Publish( Topics::Input::CaptureChanged, FInputCaptureState{ .Owner = "Console", .bCaptured = true } );
    Fixture.PublishMove( 10, 0 );
    Fixture.Drag( 10, -5 );
    Fixture.Bus.Publish( Topics::Input::MouseWheel, FInputMouseWheel{ .Delta = -120 } );
    Fixture.Tick();
    LUMEN_CHECK_TRUE( MatricesEqual( Fixture.View(), InitialView ) );

    Fixture.Bus.Publish( Topics::Input::CaptureChanged, FInputCaptureState{} );
    Fixture.Drag( 10, -5 );
    LUMEN_CHECK_FALSE( MatricesEqual( Fixture.View(), InitialView ) );
}

} // namespace Lumen
