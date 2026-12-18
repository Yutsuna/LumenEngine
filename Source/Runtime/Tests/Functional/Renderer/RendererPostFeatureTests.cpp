/**
 * @file RendererPostFeatureTests.cpp
 * @brief Functional tests for the post feature leases exposed by the renderer provider.
 */

#include <Engine/Modules/EngineRendererModule.hpp>
#include <Engine/Modules/EngineWorldModule.hpp>
#include <HAL/PlatformTime.hpp>
#include <Tests/UnitTest.hpp>

namespace Lumen
{

namespace
{

    /** @brief Counts what the render thread asks of it; draws nothing. */
    class FCountingPostFeature final : public IRenderFeature
    {
    public:

        FRenderExtensionExpected Initialize ( IRenderFeatureHost LUMEN_UNUSED &InHost,
                                              const FRenderExtent3D LUMEN_UNUSED &InExtent ) noexcept override
        {
            InitializeCount.fetch_add( 1ULL, std::memory_order_release );
            return {};
        }

        FRenderExtensionExpected Record ( const FRenderFrameExtensionContext LUMEN_UNUSED &InContext ) noexcept override
        {
            RecordCount.fetch_add( 1ULL, std::memory_order_release );
            return {};
        }

        TAtomic<UInt64> InitializeCount{ 0ULL };
        TAtomic<UInt64> RecordCount{ 0ULL };
    };

    /** @brief The renderer provider alone on the headless default device. */
    struct FPostFeatureFixture
    {
        Runtime::FEngineConfig Config = MakeConfig();
        Runtime::FEngineBus Bus;
        Runtime::FEngineWorldModule WorldModule{ Bus };
        Runtime::FEngineRendererModule RendererModule{ Bus, Config };

        static Runtime::FEngineConfig MakeConfig () noexcept
        {
            Runtime::FEngineConfig Config;
            Config.RenderingConfig.WindowWidth  = 64U;
            Config.RenderingConfig.WindowHeight = 64U;
            return Config;
        }

        FPostFeatureFixture ()
        {
            LUMEN_CHECK_HAS_VALUE( WorldModule.OnStart() );
            LUMEN_CHECK_HAS_VALUE( RendererModule.OnStart() );
            Bus.Advertise( Topics::Frame::Update, "Test" );
            Bus.Advertise( Topics::Frame::PreRender, "Test" );
        }

        [[nodiscard]] FWorldOwner CreateWorld ()
        {
            FWorldDesc Desc;
            Desc.MaxActors = 8ULL;
            Desc.Rendering.Emplace( FWorldRenderDesc{
                .TransformCapacity = 8ULL, .MeshCapacity = 8ULL, .CameraCapacity = 2ULL, .LightCapacity = 2ULL } );
            TExpected<Runtime::TRuntimeResult<FWorldOwner>, Runtime::EBusError> Created =
                Bus.Request( Topics::World::Create, Desc );
            LUMEN_CHECK_HAS_VALUE( Created );
            LUMEN_CHECK_HAS_VALUE( *Created );
            return std::move( **Created );
        }

        [[nodiscard]] FOpenSessionResult Open ( const FWorldOwner &InWorld )
        {
            const FRenderSessionDesc Desc{ .World = InWorld };
            auto Opened = Bus.Request( Topics::Renderer::OpenSession, Desc );
            LUMEN_CHECK_HAS_VALUE( Opened );
            LUMEN_CHECK_MSG( Opened->HasValue(), Opened->HasValue() ? FString{} : Opened->Error().Message );
            return std::move( *Opened );
        }

        [[nodiscard]] FAddPostFeatureResult
        Add ( const FStringView InName, const Int32 InOrder, const TSharedPtr<IRenderFeature> &InFeature )
        {
            auto Added =
                Bus.Request( Topics::Renderer::AddPostFeature,
                             FRenderPostFeatureDesc{ .Name = FString( InName ), .Order = InOrder, .Feature = InFeature } );
            LUMEN_CHECK_HAS_VALUE( Added );
            return std::move( *Added );
        }

        void Pump () noexcept
        {
            Bus.Publish( Topics::Frame::Update, Runtime::FBusFrameTick{ .DeltaSeconds = 1.0 / 60.0 } );
            Bus.Publish( Topics::Frame::PreRender, Runtime::FBusFrameTick{} );
        }

        /** @brief Runs frames until the feature has recorded at least InCount times, or a generous deadline passes. */
        [[nodiscard]] Bool PumpUntilRecorded ( const FCountingPostFeature &InFeature, const UInt64 InCount ) noexcept
        {
            const Float64 Deadline = HAL::FPlatformTime::Seconds() + 20.0;
            while ( HAL::FPlatformTime::Seconds() < Deadline )
            {
                Pump();
                if ( InFeature.RecordCount.load( std::memory_order_acquire ) >= InCount )
                {
                    return true;
                }
                HAL::FPlatformTime::Sleep( 0.002 );
            }
            return false;
        }

        void PumpFor ( const UInt32 InFrames ) noexcept
        {
            for ( UInt32 Frame = 0U; Frame < InFrames; ++Frame )
            {
                Pump();
                HAL::FPlatformTime::Sleep( 0.004 );
            }
        }
    };

} // namespace

LUMEN_TEST( RendererPostFeatureService, RegisteredBeforeTheOpenIsReplayedIntoTheSession )
{
    FPostFeatureFixture Fixture;
    const TSharedPtr<FCountingPostFeature> Feature = MakeShared<FCountingPostFeature>();
    FAddPostFeatureResult Added                    = Fixture.Add( "Counter", 0, StaticCastSharedPtr<IRenderFeature>( Feature ) );
    LUMEN_CHECK_HAS_VALUE( Added );
    LUMEN_CHECK_TRUE( Added->IsValid() );
    LUMEN_CHECK_TRUE( Added->GetName() == "Counter" );
    LUMEN_CHECK_EQ( Feature->InitializeCount.load(), 0ULL );

    FWorldOwner World         = Fixture.CreateWorld();
    FOpenSessionResult Opened = Fixture.Open( World );
    LUMEN_CHECK_HAS_VALUE( Opened );
    LUMEN_CHECK_TRUE( Fixture.PumpUntilRecorded( *Feature, 2ULL ) );
    LUMEN_CHECK_EQ( Feature->InitializeCount.load(), 1ULL );
}

LUMEN_TEST( RendererPostFeatureService, AddedWhileASessionIsOpenJoinsTheNextFrames )
{
    FPostFeatureFixture Fixture;
    FWorldOwner World         = Fixture.CreateWorld();
    FOpenSessionResult Opened = Fixture.Open( World );
    LUMEN_CHECK_HAS_VALUE( Opened );
    Fixture.PumpFor( 3U );

    const TSharedPtr<FCountingPostFeature> Feature = MakeShared<FCountingPostFeature>();
    FAddPostFeatureResult Added                    = Fixture.Add( "Late", 5, StaticCastSharedPtr<IRenderFeature>( Feature ) );
    LUMEN_CHECK_HAS_VALUE( Added );
    LUMEN_CHECK_TRUE( Fixture.PumpUntilRecorded( *Feature, 2ULL ) );
    LUMEN_CHECK_EQ( Feature->InitializeCount.load(), 1ULL );
}

LUMEN_TEST( RendererPostFeatureService, TheLastLeaseReleaseRemovesTheFeatureFromTheFrame )
{
    FPostFeatureFixture Fixture;
    FWorldOwner World         = Fixture.CreateWorld();
    FOpenSessionResult Opened = Fixture.Open( World );
    LUMEN_CHECK_HAS_VALUE( Opened );

    const TSharedPtr<FCountingPostFeature> Feature = MakeShared<FCountingPostFeature>();
    FAddPostFeatureResult Added                    = Fixture.Add( "Counter", 0, StaticCastSharedPtr<IRenderFeature>( Feature ) );
    LUMEN_CHECK_HAS_VALUE( Added );
    FRenderPostFeatureHandle Copy = *Added;
    LUMEN_CHECK_TRUE( Fixture.PumpUntilRecorded( *Feature, 2ULL ) );

    /* A remaining copy keeps it registered. */
    Added->Reset();
    Fixture.PumpFor( 5U );
    const UInt64 StillRecording = Feature->RecordCount.load();
    LUMEN_CHECK_TRUE( Fixture.PumpUntilRecorded( *Feature, StillRecording + 2ULL ) );

    /* The last release removes it: once the removal landed, the count stops moving. */
    Copy.Reset();
    Fixture.PumpFor( 20U );
    const UInt64 AfterRemoval = Feature->RecordCount.load();
    Fixture.PumpFor( 20U );
    LUMEN_CHECK_EQ( Feature->RecordCount.load(), AfterRemoval );
}

LUMEN_TEST( RendererPostFeatureService, RefusesInvalidDescriptorsAndDuplicateNamesButReusesAReleasedName )
{
    FPostFeatureFixture Fixture;
    const TSharedPtr<FCountingPostFeature> Feature = MakeShared<FCountingPostFeature>();

    FAddPostFeatureResult Unnamed = Fixture.Add( "", 0, StaticCastSharedPtr<IRenderFeature>( Feature ) );
    LUMEN_CHECK_HAS_ERROR( Unnamed );
    LUMEN_CHECK_EQ( Unnamed.Error().Code, ERendererError::InvalidDesc );
    FAddPostFeatureResult Featureless = Fixture.Add( "Null", 0, {} );
    LUMEN_CHECK_HAS_ERROR( Featureless );

    FAddPostFeatureResult First = Fixture.Add( "Counter", 0, StaticCastSharedPtr<IRenderFeature>( Feature ) );
    LUMEN_CHECK_HAS_VALUE( First );
    FAddPostFeatureResult Second = Fixture.Add( "Counter", 1, StaticCastSharedPtr<IRenderFeature>( Feature ) );
    LUMEN_CHECK_HAS_ERROR( Second );
    LUMEN_CHECK_EQ( Second.Error().Code, ERendererError::InvalidState );
    LUMEN_CHECK_TRUE( Second.Error().Message.find( "Counter" ) != FString::npos );

    First->Reset();
    FAddPostFeatureResult Again = Fixture.Add( "Counter", 0, StaticCastSharedPtr<IRenderFeature>( Feature ) );
    LUMEN_CHECK_HAS_VALUE( Again );
}

} // namespace Lumen
