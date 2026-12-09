/**
 * @file RendererServiceTests.cpp
 * @brief Functional tests for RegisterGeometry queueing and session descriptor plumbing.
 */

#include <Engine/Modules/EngineRendererModule.hpp>
#include <Engine/Modules/EngineWorldModule.hpp>
#include <Tests/UnitTest.hpp>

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

    [[nodiscard]] FWorldHandle CreateWorld ( Runtime::FEngineBus &InBus )
    {
        TExpected<Runtime::TRuntimeResult<FWorldHandle>, Runtime::EBusError> Created =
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

    [[nodiscard]] FRenderSessionDesc MakeSessionDesc ( const FWorldHandle &InWorld ) noexcept
    {
        return {
            .World         = &InWorld,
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
        }
    };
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
    FWorldHandle World = CreateWorld( Fixture.Bus );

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
    FWorldHandle World = CreateWorld( Fixture.Bus );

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
    FWorldHandle World = CreateWorld( Fixture.Bus );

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
    FWorldHandle World = CreateWorld( Fixture.Bus );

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
    FWorldHandle World = CreateWorld( Fixture.Bus );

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

} // namespace Lumen
