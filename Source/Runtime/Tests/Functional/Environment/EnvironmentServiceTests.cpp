/**
 * @file EnvironmentServiceTests.cpp
 * @brief Functional tests for the engine environment provider (Drive, reset, publication).
 */

#include <Engine/Modules/EngineEnvironmentModule.hpp>
#include <Engine/Modules/EngineWorldModule.hpp>
#include <Engine/Modules/EnvironmentMath.hpp>
#include <HAL/PlatformTime.hpp>
#include <Maths/Scalar.hpp>
#include <Services/WorldServiceTestAccess.hpp>
#include <Tests/UnitTest.hpp>

namespace Lumen
{

namespace
{

    /** @brief Captures published render states (count, last state, generation sequence). */
    struct FRenderStateRecorder final
    {
        static constexpr Int32 MaxRecorded = 64;

        Int32 Count                     = 0;
        UInt64 Generations[MaxRecorded] = {};
        FEnvironmentRenderState Last{};

        void Receive ( const FEnvironmentRenderState &InState ) noexcept
        {
            if ( Count < MaxRecorded )
            {
                Generations[Count] = InState.State.Generation;
            }
            Last = InState;
            ++Count;
        }
    };

    /**
     * @struct FEnvironmentFixture
     * @brief One bus with the world and environment providers, a world and a state recorder.
     * @details Member declaration order is destruction order in reverse: the owner closes its
     *          world while both providers are still alive, then the providers detach from the bus.
     */
    struct FEnvironmentFixture final
    {
        Runtime::FEngineBus Bus;
        Runtime::FEngineWorldModule WorldModule{ Bus };
        Runtime::FEngineEnvironmentModule EnvironmentModule{ Bus };
        FWorldOwner World;
        FRenderStateRecorder Recorder;
        FSubscription Subscription;

        FEnvironmentFixture ()
            : Subscription(
                  Bus.Subscribe<&FRenderStateRecorder::Receive>( Topics::Environment::RenderStateChanged, &Recorder, "Test" ) )
        {
            LUMEN_CHECK_HAS_VALUE( WorldModule.OnStart() );
            LUMEN_CHECK_HAS_VALUE( EnvironmentModule.OnStart() );
            Bus.Advertise( Topics::Frame::Update, "Test" );

            FWorldDesc Desc;
            Desc.MaxActors = 4ULL;
            auto Created   = Bus.Request( Topics::World::Create, Desc );
            LUMEN_CHECK_HAS_VALUE( Created );
            LUMEN_CHECK_HAS_VALUE( *Created );
            World = std::move( **Created );
        }

        [[nodiscard]] Runtime::TRuntimeResult<FEnvironmentHandle> Create ( const FEnvironmentDesc &InDesc )
        {
            auto Reply = Bus.Request( Topics::Environment::Create, InDesc );
            LUMEN_CHECK_HAS_VALUE( Reply );
            return *Reply;
        }

        void Drive ( const FEnvironmentHandle &InHandle, const Float32 InTimeRate, const Float32 InCloudRate ) noexcept
        {
            Bus.Send( Topics::Environment::Drive, FEnvironmentDriveRequest{ .Target                 = FEnvironmentRef{ InHandle },
                                                                            .TimeRateHoursPerSecond = InTimeRate,
                                                                            .CloudRatePerSecond     = InCloudRate } );
        }

        void Tick ( const Float64 InDeltaSeconds ) noexcept
        {
            Bus.Publish( Topics::Frame::Update, Runtime::FBusFrameTick{ .DeltaSeconds = InDeltaSeconds } );
        }
    };

    /** @brief Whether two direction vectors agree componentwise within tolerance. */
    [[nodiscard]] Bool DirectionsNear ( const Maths::FVec3f &InLeft, const Maths::FVec3f &InRight ) noexcept
    {
        return Maths::Abs( InLeft.X - InRight.X ) <= 1.0e-4F and Maths::Abs( InLeft.Y - InRight.Y ) <= 1.0e-4F and
               Maths::Abs( InLeft.Z - InRight.Z ) <= 1.0e-4F;
    }

    /** @brief Expected sun direction of the fixture defaults at one fractional hour. */
    [[nodiscard]] Maths::FVec3f ExpectedDirection ( const Float64 InHours ) noexcept
    {
        return Runtime::Internal::ComputeSunState( InHours, 45.0F, 172U, 0.53F, 1.0F, 2.0F ).Direction;
    }

} // namespace

LUMEN_TEST( EnvironmentService, CreatePublishesInitialState )
{
    FEnvironmentFixture Fixture;
    auto Created = Fixture.Create( FEnvironmentDesc{ .World = Fixture.World } );

    LUMEN_CHECK_HAS_VALUE( Created );
    LUMEN_CHECK_TRUE( ( *Created ).IsValid() );
    LUMEN_CHECK_EQ( ( *Created ).GetId(), FEnvironmentId{ 1ULL } );

    LUMEN_CHECK_EQ( Fixture.Recorder.Count, 1 );
    LUMEN_CHECK_EQ( Fixture.Recorder.Last.WorldId, Fixture.World.GetWorldId() );
    LUMEN_CHECK( Fixture.Recorder.Last.State.Generation >= 1ULL );
    LUMEN_CHECK_TRUE( DirectionsNear( Fixture.Recorder.Last.State.SunDirection, ExpectedDirection( 12.0 ) ) );
    LUMEN_CHECK_TRUE( Maths::IsEqual( Fixture.Recorder.Last.State.CloudCoverage, 0.4F ) );
}

LUMEN_TEST( EnvironmentService, SecondCreateOnSameWorldIsRejected )
{
    FEnvironmentFixture Fixture;
    auto First = Fixture.Create( FEnvironmentDesc{ .World = Fixture.World } );
    LUMEN_CHECK_HAS_VALUE( First );

    auto Second = Fixture.Create( FEnvironmentDesc{ .World = Fixture.World } );
    LUMEN_CHECK_HAS_ERROR( Second );
    LUMEN_CHECK_EQ( Second.Error().Code, Runtime::ERuntimeErrorCode::InvalidDesc );
}

LUMEN_TEST( EnvironmentService, InvalidDescriptorsConsumeNoIdentifier )
{
    FEnvironmentFixture Fixture;

    const FEnvironmentDesc BadLatitude{ .World = Fixture.World, .Time = { .Latitude = 91.0F } };
    LUMEN_CHECK_HAS_ERROR( Fixture.Create( BadLatitude ) );

    const FEnvironmentDesc BadDay{ .World = Fixture.World, .Time = { .DayOfYear = 0U } };
    LUMEN_CHECK_HAS_ERROR( Fixture.Create( BadDay ) );

    const FEnvironmentDesc BadRate{ .World = Fixture.World, .Time = { .Rate = -1.0F } };
    LUMEN_CHECK_HAS_ERROR( Fixture.Create( BadRate ) );

    const FEnvironmentDesc BadTurbidity{ .World = Fixture.World, .Sky = { .Turbidity = 0.5F } };
    LUMEN_CHECK_HAS_ERROR( Fixture.Create( BadTurbidity ) );

    const FEnvironmentDesc BadThickness{ .World = Fixture.World, .Clouds = { .Thickness = 0.0F } };
    LUMEN_CHECK_HAS_ERROR( Fixture.Create( BadThickness ) );

    const FEnvironmentDesc BadCoverage{ .World = Fixture.World, .Clouds = { .Coverage = 1.5F } };
    LUMEN_CHECK_HAS_ERROR( Fixture.Create( BadCoverage ) );

    const FEnvironmentDesc CubemapSky{ .World = Fixture.World,
                                       .Sky   = { .Source = ESkySource::Cubemap, .Cubemap = "Skies/Overcast" } };
    const auto CubemapResult = Fixture.Create( CubemapSky );
    LUMEN_CHECK_HAS_ERROR( CubemapResult );
    LUMEN_CHECK_EQ( CubemapResult.Error().Code, Runtime::ERuntimeErrorCode::InvalidDesc );

    const FEnvironmentDesc StrayCubemap{ .World = Fixture.World, .Sky = { .Cubemap = "Skies/Overcast" } };
    LUMEN_CHECK_HAS_ERROR( Fixture.Create( StrayCubemap ) );

    /* Nothing was consumed: the first valid creation still receives identifier 1. */
    auto Created = Fixture.Create( FEnvironmentDesc{ .World = Fixture.World } );
    LUMEN_CHECK_HAS_VALUE( Created );
    LUMEN_CHECK_EQ( ( *Created ).GetId(), FEnvironmentId{ 1ULL } );
}

LUMEN_TEST( EnvironmentService, InvalidWorldIsRejected )
{
    FEnvironmentFixture Fixture;

    auto Created = Fixture.Create( FEnvironmentDesc{} );
    LUMEN_CHECK_HAS_ERROR( Created );
    LUMEN_CHECK_EQ( Created.Error().Code, Runtime::ERuntimeErrorCode::InvalidState );
}

LUMEN_TEST( EnvironmentService, HeldDriveAdvancesClockAcrossMidnight )
{
    FEnvironmentFixture Fixture;
    auto Created = Fixture.Create( FEnvironmentDesc{ .World = Fixture.World, .Time = { .Clock = 23H } } );
    LUMEN_CHECK_HAS_VALUE( Created );
    const FEnvironmentHandle Handle     = *Created;
    const Int32 PublicationsAfterCreate = Fixture.Recorder.Count;

    /* 2 h/s held for one real second: 23:00 + 2 h wraps to 01:00. */
    Fixture.Drive( Handle, 2.0F, 0.0F );
    Fixture.Tick( 1.0 );

    LUMEN_CHECK_EQ( Fixture.Recorder.Count, PublicationsAfterCreate + 1 );
    LUMEN_CHECK_TRUE( DirectionsNear( Fixture.Recorder.Last.State.SunDirection, ExpectedDirection( 1.0 ) ) );

    /* The rate is held state: a second tick advances two more hours (to 03:00). */
    Fixture.Tick( 1.0 );
    LUMEN_CHECK_EQ( Fixture.Recorder.Count, PublicationsAfterCreate + 2 );
    LUMEN_CHECK_TRUE( DirectionsNear( Fixture.Recorder.Last.State.SunDirection, ExpectedDirection( 3.0 ) ) );

    /* Generations strictly increase across publications. */
    LUMEN_CHECK( Fixture.Recorder.Generations[Fixture.Recorder.Count - 1] >
                 Fixture.Recorder.Generations[Fixture.Recorder.Count - 2] );

    /* Drive back to zero: ticks at zero authored drift publish nothing. */
    Fixture.Drive( Handle, 0.0F, 0.0F );
    const Int32 PublicationsAtRest = Fixture.Recorder.Count;
    Fixture.Tick( 1.0 );
    Fixture.Tick( 1.0 );
    LUMEN_CHECK_EQ( Fixture.Recorder.Count, PublicationsAtRest );
}

LUMEN_TEST( EnvironmentService, AuthoredDriftRunsWithoutDrive )
{
    FEnvironmentFixture Fixture;
    auto Created = Fixture.Create( FEnvironmentDesc{ .World = Fixture.World, .Time = { .Rate = 1.0F } } );
    LUMEN_CHECK_HAS_VALUE( Created );

    /* 1 h/s authored drift over half a second: 12:00 -> 12:30. */
    Fixture.Tick( 0.5 );
    LUMEN_CHECK_TRUE( DirectionsNear( Fixture.Recorder.Last.State.SunDirection, ExpectedDirection( 12.5 ) ) );
}

LUMEN_TEST( EnvironmentService, DriveRatesAreClamped )
{
    FEnvironmentFixture Fixture;
    auto Created = Fixture.Create( FEnvironmentDesc{ .World = Fixture.World } );
    LUMEN_CHECK_HAS_VALUE( Created );
    const FEnvironmentHandle Handle = *Created;

    /* Requests far outside the public bounds clamp to (+100 h/s, +2/s). */
    Fixture.Drive( Handle, 500.0F, 5.0F );
    Fixture.Tick( 0.01 );

    /* +100 h/s * 0.01 s = +1 h (12:00 -> 13:00); coverage 0.4 + 2 * 0.01 = 0.42. */
    LUMEN_CHECK_TRUE( DirectionsNear( Fixture.Recorder.Last.State.SunDirection, ExpectedDirection( 13.0 ) ) );
    LUMEN_CHECK_TRUE( Maths::IsEqual( Fixture.Recorder.Last.State.CloudCoverage, 0.42F, 1.0e-6F ) );
}

LUMEN_TEST( EnvironmentService, ResetRestoresAuthoredStateAndZeroesRates )
{
    FEnvironmentFixture Fixture;
    auto Created =
        Fixture.Create( FEnvironmentDesc{ .World = Fixture.World, .Time = { .Clock = 23H }, .Clouds = { .Coverage = 0.9F } } );
    LUMEN_CHECK_HAS_VALUE( Created );
    const FEnvironmentHandle Handle = *Created;

    Fixture.Drive( Handle, 2.0F, -0.5F );
    Fixture.Tick( 1.0 );
    const Int32 PublicationsBeforeReset = Fixture.Recorder.Count;
    const UInt64 GenerationBeforeReset  = Fixture.Recorder.Last.State.Generation;

    Fixture.Bus.Send( Topics::Environment::Reset, FEnvironmentResetRequest{ .Target = FEnvironmentRef{ Handle } } );

    LUMEN_CHECK_EQ( Fixture.Recorder.Count, PublicationsBeforeReset + 1 );
    LUMEN_CHECK( Fixture.Recorder.Last.State.Generation > GenerationBeforeReset );
    LUMEN_CHECK_TRUE( DirectionsNear( Fixture.Recorder.Last.State.SunDirection, ExpectedDirection( 23.0 ) ) );
    LUMEN_CHECK_TRUE( Maths::IsEqual( Fixture.Recorder.Last.State.CloudCoverage, 0.9F ) );

    /* Rates zeroed and authored drift is 0: further ticks stay silent. */
    Fixture.Tick( 1.0 );
    LUMEN_CHECK_EQ( Fixture.Recorder.Count, PublicationsBeforeReset + 1 );
}

LUMEN_TEST( EnvironmentService, ReleasePublishesDefaultDaylight )
{
    FEnvironmentFixture Fixture;
    auto Created =
        Fixture.Create( FEnvironmentDesc{ .World = Fixture.World, .Time = { .Clock = 0H }, .Clouds = { .Coverage = 0.9F } } );
    LUMEN_CHECK_HAS_VALUE( Created );
    FEnvironmentHandle Handle             = *Created;
    const UInt64 GenerationBeforeRelease  = Fixture.Recorder.Last.State.Generation;
    const Int32 PublicationsBeforeRelease = Fixture.Recorder.Count;

    ( *Created ).Reset();
    Handle.Reset();
    Fixture.Tick( 0.016 );

    LUMEN_CHECK_EQ( Fixture.Recorder.Count, PublicationsBeforeRelease + 1 );
    LUMEN_CHECK( Fixture.Recorder.Last.State.Generation > GenerationBeforeRelease );
    LUMEN_CHECK_TRUE( ( Fixture.Recorder.Last.State.SunDirection == Maths::FVec3f{ 0.0F, 1.0F, 0.0F } ) );
    LUMEN_CHECK_TRUE( ( Fixture.Recorder.Last.State.SunColor == Maths::FVec3f{ 1.0F, 1.0F, 1.0F } ) );
    LUMEN_CHECK_TRUE( Maths::IsEqual( Fixture.Recorder.Last.State.CloudCoverage, 0.4F ) );

    /* The world frees up: a fresh environment can be created for it, with a fresh generation. */
    auto Recreated = Fixture.Create( FEnvironmentDesc{ .World = Fixture.World } );
    LUMEN_CHECK_HAS_VALUE( Recreated );
    LUMEN_CHECK( Fixture.Recorder.Last.State.Generation > GenerationBeforeRelease );

    /* A stale drive on the released handle is a no-op: no crash, no publication. */
    const Int32 PublicationsNow = Fixture.Recorder.Count;
    Fixture.Drive( Handle, 5.0F, 0.0F );
    Fixture.Tick( 1.0 );
    LUMEN_CHECK_EQ( Fixture.Recorder.Count, PublicationsNow );
}

LUMEN_TEST( EnvironmentService, StaleRefDriveAndResetAreNoOps )
{
    FEnvironmentFixture Fixture;

    /* Never-created id: commands are documented no-ops. */
    FEnvironmentHandle Empty;
    Fixture.Drive( Empty, 1.0F, 1.0F );
    Fixture.Bus.Send( Topics::Environment::Reset, FEnvironmentResetRequest{ .Target = FEnvironmentRef{ Empty } } );
    Fixture.Tick( 1.0 );

    LUMEN_CHECK_EQ( Fixture.Recorder.Count, 0 );
}

LUMEN_TEST( EnvironmentService, WindOffsetWrapsWithoutPublishingDuplicates )
{
    FEnvironmentFixture Fixture;
    auto Created = Fixture.Create( FEnvironmentDesc{ .World = Fixture.World, .Clouds = { .WindSpeed = 1000.0F } } );
    LUMEN_CHECK_HAS_VALUE( Created );

    /* 1000 m/s for 10 s = 10000 m, wrapped by whole 4000 m tiles to 2000 m. */
    Fixture.Tick( 10.0 );
    LUMEN_CHECK_TRUE( Maths::IsEqual( Fixture.Recorder.Last.State.CloudWindOffset, 2000.0F, 1.0e-3F ) );
}

} // namespace Lumen
