/**
 * @file RendererTechniqueTests.cpp
 * @brief Functional tests for the live technique switch exposed by the Runtime: provider and console surface.
 */

#include "../Console/ConsoleStub.hpp"

#include <Engine/Modules/EngineRendererModule.hpp>
#include <Engine/Modules/EngineRendererSettingsModule.hpp>
#include <Engine/Modules/EngineShaderModule.hpp>
#include <Engine/Modules/EngineWorldModule.hpp>
#include <HAL/PlatformTime.hpp>
#include <Tests/UnitTest.hpp>

namespace Lumen
{

namespace
{

    constexpr ERenderTechniqueMask BothTechniques = ERenderTechniqueMask::Raster | ERenderTechniqueMask::PathTracing;

    /** @brief Records what the provider announces and what clients request, like any other module would. */
    class FTechniqueProbe final : public Runtime::FEngineModule
    {
    public:

        explicit FTechniqueProbe ( Runtime::FEngineBus &InBus ) noexcept : FEngineModule( InBus, "Probe" )
        {
            /* */
        }

        TOptional<FRenderTechniqueState> Last;
        UInt32 AnnouncementCount = 0U;
        TVector<FRenderTechniqueRequest> Requests;

    protected:

        [[nodiscard]] Runtime::TRuntimeResult<void> OnStartImpl () noexcept override
        {
            Subscribe( Topics::Renderer::TechniqueChanged, this, &FTechniqueProbe::OnChanged, Runtime::EBusTopicNeed::Optional );
            return {};
        }

    private:

        void OnChanged ( const FRenderTechniqueState &InState ) noexcept
        {
            Last.Emplace( InState );
            ++AnnouncementCount;
        }
    };

    /** @brief Stands for the renderer provider on the command side: keeps every request it receives. */
    class FRequestSink final : public Runtime::FEngineModule
    {
    public:

        explicit FRequestSink ( Runtime::FEngineBus &InBus ) noexcept : FEngineModule( InBus, "Sink" )
        {
            /* */
        }

        TVector<FRenderTechniqueRequest> Requests;

    protected:

        [[nodiscard]] Runtime::TRuntimeResult<void> OnStartImpl () noexcept override
        {
            Advertise( Topics::Renderer::SetTechnique );
            Subscribe( Topics::Renderer::SetTechnique, this, &FRequestSink::OnRequest );
            return {};
        }

    private:

        void OnRequest ( const FRenderTechniqueRequest &InRequest ) noexcept
        {
            Requests.push_back( InRequest );
        }
    };

    /* */

    [[nodiscard]] FRenderTechniqueState MakeState ( const Bool bInOpen,
                                                    const ERenderTechnique InTechnique,
                                                    const ERenderTechniqueMask InAllowed,
                                                    const FPathTracingDesc &InBudget = {} ) noexcept
    {
        return FRenderTechniqueState{ .bSessionOpen       = bInOpen,
                                      .Technique          = InTechnique,
                                      .bAllowsRaster      = Contains( InAllowed, ERenderTechnique::Raster ),
                                      .bAllowsPathTracing = Contains( InAllowed, ERenderTechnique::PathTracing ),
                                      .PathTracing        = InBudget };
    }

    /* */

    /** @brief The console surface alone: no renderer, the provider is played by the test through the bus. */
    struct FSettingsFixture
    {
        Runtime::FEngineBus Bus;
        Tests::FConsoleStub Console{ Bus };
        FRequestSink Sink{ Bus };
        Runtime::FEngineRendererSettingsModule Settings{ Bus };
        Script::FCallArena Arena;

        static constexpr USize Technique     = 0ULL;
        static constexpr USize MaxBounces    = 1ULL;
        static constexpr USize TargetSamples = 2ULL;
        static constexpr USize Denoise       = 3ULL;
        static constexpr USize AutoExposure  = 4ULL;
        static constexpr USize Exposure      = 5ULL;

        FSettingsFixture ()
        {
            LUMEN_CHECK_HAS_VALUE( Console.OnStart() );
            LUMEN_CHECK_HAS_VALUE( Sink.OnStart() );
            LUMEN_CHECK_HAS_VALUE( Settings.OnStart() );
            LUMEN_CHECK_EQ( Console.Variables.size(), 6ULL );
            Bus.Advertise( Topics::Renderer::TechniqueChanged, "Test" );
        }

        void Announce ( const FRenderTechniqueState &InState )
        {
            Bus.Publish( Topics::Renderer::TechniqueChanged, InState );
        }

        [[nodiscard]] Script::TScriptResult<void> Set ( const USize InVariable, const FStringView InText ) noexcept
        {
            const FConsoleVariableRegistration &Registration = Console.Variables[InVariable].Registration;
            return Registration.Set( Registration.Context, Script::FValue::MakeString( FString( InText ) ), Arena );
        }

        [[nodiscard]] Script::TScriptResult<Script::FValue> Get ( const USize InVariable ) noexcept
        {
            const FConsoleVariableRegistration &Registration = Console.Variables[InVariable].Registration;
            return Registration.Get( Registration.Context );
        }
    };

} // namespace

LUMEN_TEST( FRendererSettings, WritesFailAsUnavailableWithoutASession )
{
    FSettingsFixture Fixture;

    const Script::TScriptResult<void> Switched = Fixture.Set( FSettingsFixture::Technique, "PathTracing" );
    LUMEN_CHECK_HAS_ERROR( Switched );
    LUMEN_CHECK_TRUE( Switched.Error().Code == Script::EScriptErrorCode::Unavailable );

    const Script::TScriptResult<void> Edited = Fixture.Set( FSettingsFixture::MaxBounces, "4" );
    LUMEN_CHECK_HAS_ERROR( Edited );
    LUMEN_CHECK_TRUE( Edited.Error().Code == Script::EScriptErrorCode::Unavailable );

    /* Reads answer with the defaults: a getter has no error channel. */
    LUMEN_CHECK_HAS_VALUE( Fixture.Get( FSettingsFixture::Technique ) );
    LUMEN_CHECK_TRUE( Fixture.Sink.Requests.empty() );
}

LUMEN_TEST( FRendererSettings, RefusesATechniqueTheSessionDoesNotAllow )
{
    FSettingsFixture Fixture;
    Fixture.Announce( MakeState( true, ERenderTechnique::Raster, ERenderTechniqueMask::Raster ) );

    const Script::TScriptResult<void> Result = Fixture.Set( FSettingsFixture::Technique, "PathTracing" );
    LUMEN_CHECK_HAS_ERROR( Result );
    LUMEN_CHECK_TRUE( Result.Error().Code == Script::EScriptErrorCode::Rejected );
    LUMEN_CHECK_TRUE( Result.Error().Message.find( "PathTracing" ) != FString::npos );
    LUMEN_CHECK_TRUE( Fixture.Sink.Requests.empty() );

    /* The technique already running is allowed even when it is the only one. */
    LUMEN_CHECK_HAS_VALUE( Fixture.Set( FSettingsFixture::Technique, "Raster" ) );
    LUMEN_CHECK_EQ( Fixture.Sink.Requests.size(), 1ULL );
}

LUMEN_TEST( FRendererSettings, SendsTheRequestWithTheBudgetTheSessionHolds )
{
    FSettingsFixture Fixture;
    Fixture.Announce( MakeState( true, ERenderTechnique::Raster, BothTechniques, FPathTracingDesc{ .MaxBounces = 5U } ) );

    LUMEN_CHECK_HAS_VALUE( Fixture.Set( FSettingsFixture::Technique, "PathTracing" ) );
    LUMEN_CHECK_EQ( Fixture.Sink.Requests.size(), 1ULL );
    LUMEN_CHECK_TRUE( Fixture.Sink.Requests[0ULL].Technique == ERenderTechnique::PathTracing );
    LUMEN_CHECK_EQ( Fixture.Sink.Requests[0ULL].PathTracing.MaxBounces, 5U );
}

LUMEN_TEST( FRendererSettings, EditsTheBudgetWithoutSwitchingAwayFromRaster )
{
    FSettingsFixture Fixture;
    Fixture.Announce( MakeState( true, ERenderTechnique::Raster, BothTechniques ) );

    LUMEN_CHECK_HAS_VALUE( Fixture.Set( FSettingsFixture::MaxBounces, "12" ) );
    LUMEN_CHECK_TRUE( Fixture.Sink.Requests.empty() );

    const Script::TScriptResult<Script::FValue> Read = Fixture.Get( FSettingsFixture::MaxBounces );
    LUMEN_CHECK_HAS_VALUE( Read );

    /* The edit is kept for the switch that follows. */
    LUMEN_CHECK_HAS_VALUE( Fixture.Set( FSettingsFixture::Technique, "PathTracing" ) );
    LUMEN_CHECK_EQ( Fixture.Sink.Requests.size(), 1ULL );
    LUMEN_CHECK_EQ( Fixture.Sink.Requests[0ULL].PathTracing.MaxBounces, 12U );
}

LUMEN_TEST( FRendererSettings, AWriteIsReadBackBeforeTheRendererReportsIt )
{
    FSettingsFixture Fixture;
    Fixture.Announce( MakeState( true, ERenderTechnique::PathTracing, BothTechniques ) );

    LUMEN_CHECK_HAS_VALUE( Fixture.Set( FSettingsFixture::Technique, "Raster" ) );
    const Script::TScriptResult<Script::FValue> Read = Fixture.Get( FSettingsFixture::Technique );
    LUMEN_CHECK_HAS_VALUE( Read );
    LUMEN_CHECK_EQ( Read->Text, FString( "Raster" ) );

    /* A budget edited before the switch is reported does not ask for path tracing again. */
    LUMEN_CHECK_HAS_VALUE( Fixture.Set( FSettingsFixture::MaxBounces, "12" ) );
    LUMEN_CHECK_EQ( Fixture.Sink.Requests.size(), 1ULL );
}

LUMEN_TEST( FRendererSettings, ResendsTheBudgetWhilePathTracingRuns )
{
    FSettingsFixture Fixture;
    Fixture.Announce( MakeState( true, ERenderTechnique::PathTracing, BothTechniques ) );

    LUMEN_CHECK_HAS_VALUE( Fixture.Set( FSettingsFixture::Exposure, "2" ) );
    LUMEN_CHECK_HAS_VALUE( Fixture.Set( FSettingsFixture::Denoise, "false" ) );
    LUMEN_CHECK_HAS_VALUE( Fixture.Set( FSettingsFixture::AutoExposure, "true" ) );
    LUMEN_CHECK_HAS_VALUE( Fixture.Set( FSettingsFixture::TargetSamples, "64" ) );
    LUMEN_CHECK_EQ( Fixture.Sink.Requests.size(), 4ULL );

    const FRenderTechniqueRequest &Last = Fixture.Sink.Requests.back();
    LUMEN_CHECK_TRUE( Last.Technique == ERenderTechnique::PathTracing );
    LUMEN_CHECK_EQ( Last.PathTracing.Exposure, 2.0F );
    LUMEN_CHECK_FALSE( Last.PathTracing.bDenoise );
    LUMEN_CHECK_TRUE( Last.PathTracing.bAutoExposure );
    LUMEN_CHECK_EQ( Last.PathTracing.TargetSamples, 64U );
}

LUMEN_TEST( FRendererSettings, RefusesABudgetOutsideItsRangeAndKeepsTheOldOne )
{
    FSettingsFixture Fixture;
    Fixture.Announce( MakeState( true, ERenderTechnique::PathTracing, BothTechniques ) );

    const Script::TScriptResult<void> Result = Fixture.Set( FSettingsFixture::MaxBounces, "0" );
    LUMEN_CHECK_HAS_ERROR( Result );
    LUMEN_CHECK_TRUE( Result.Error().Code == Script::EScriptErrorCode::InvalidArguments );
    LUMEN_CHECK_TRUE( Fixture.Sink.Requests.empty() );

    LUMEN_CHECK_HAS_ERROR( Fixture.Set( FSettingsFixture::Exposure, "-1" ) );
    LUMEN_CHECK_TRUE( Fixture.Sink.Requests.empty() );
}

LUMEN_TEST( FRendererSettings, ClosedSessionMakesWritesUnavailableAgain )
{
    FSettingsFixture Fixture;
    Fixture.Announce( MakeState( true, ERenderTechnique::Raster, BothTechniques ) );
    LUMEN_CHECK_HAS_VALUE( Fixture.Set( FSettingsFixture::Technique, "Raster" ) );

    Fixture.Announce( FRenderTechniqueState{} );
    const Script::TScriptResult<void> Result = Fixture.Set( FSettingsFixture::Technique, "Raster" );
    LUMEN_CHECK_HAS_ERROR( Result );
    LUMEN_CHECK_TRUE( Result.Error().Code == Script::EScriptErrorCode::Unavailable );
}

/* */

LUMEN_TEST( FRenderSessionDesc, RefusesAnAllowedMaskWithUndefinedBits )
{
    FRenderSessionDesc Desc;
    Desc.AllowedTechniques = BothTechniques;
    LUMEN_CHECK_HAS_VALUE( Desc.Validate() );

    Desc.AllowedTechniques = static_cast<ERenderTechniqueMask>( 0x84U );
    LUMEN_CHECK_HAS_ERROR( Desc.Validate() );
    LUMEN_CHECK_EQ( Desc.Validate().Error().Code, ERendererError::InvalidDesc );
}

namespace
{

    /** @brief The renderer provider, with the shader provider it needs for path tracing, on the headless default device. */
    struct FTechniqueFixture
    {
        Runtime::FEngineConfig Config = MakeConfig();
        Runtime::FEngineBus Bus;
        Runtime::FEngineWorldModule WorldModule{ Bus };
        Runtime::FEngineShaderModule ShaderModule{ Bus };
        Runtime::FEngineRendererModule RendererModule{ Bus, Config, nullptr, &ShaderModule };
        FTechniqueProbe Probe{ Bus };

        static Runtime::FEngineConfig MakeConfig () noexcept
        {
            Runtime::FEngineConfig Config;
            Config.RenderingConfig.WindowWidth  = 64U;
            Config.RenderingConfig.WindowHeight = 64U;
            return Config;
        }

        FTechniqueFixture ()
        {
            LUMEN_CHECK_HAS_VALUE( Probe.OnStart() );
            LUMEN_CHECK_HAS_VALUE( WorldModule.OnStart() );
            LUMEN_CHECK_HAS_VALUE( ShaderModule.OnStart() );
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

        [[nodiscard]] FOpenSessionResult
        Open ( const FWorldOwner &InWorld, const ERenderTechnique InTechnique, const ERenderTechniqueMask InAllowed )
        {
            const FRenderSessionDesc Desc{ .World = InWorld, .Technique = InTechnique, .AllowedTechniques = InAllowed };
            auto Opened = Bus.Request( Topics::Renderer::OpenSession, Desc );
            LUMEN_CHECK_HAS_VALUE( Opened );
            LUMEN_CHECK_MSG( Opened->HasValue(), Opened->HasValue() ? FString{} : Opened->Error().Message );
            return std::move( *Opened );
        }

        void Pump () noexcept
        {
            Bus.Publish( Topics::Frame::Update, Runtime::FBusFrameTick{ .DeltaSeconds = 1.0 / 60.0 } );
            Bus.Publish( Topics::Frame::PreRender, Runtime::FBusFrameTick{} );
        }

        /** @brief Runs frames until the probe sees the technique, or a generous deadline passes. */
        [[nodiscard]] Bool PumpUntilTechnique ( const ERenderTechnique InTechnique ) noexcept
        {
            const Float64 Deadline = HAL::FPlatformTime::Seconds() + 20.0;
            while ( HAL::FPlatformTime::Seconds() < Deadline )
            {
                Pump();
                if ( Probe.Last and Probe.Last->Technique == InTechnique )
                {
                    return true;
                }
                HAL::FPlatformTime::Sleep( 0.002 );
            }
            return false;
        }
    };

} // namespace

LUMEN_TEST( RendererTechniqueService, OpenAnnouncesTheStartingTechniqueAndWhatItAllows )
{
    FTechniqueFixture Fixture;
    FWorldOwner World = Fixture.CreateWorld();

    FOpenSessionResult Opened = Fixture.Open( World, ERenderTechnique::Raster, BothTechniques );
    LUMEN_CHECK_HAS_VALUE( Opened );
    LUMEN_CHECK_TRUE( Fixture.Probe.Last.HasValue() );
    LUMEN_CHECK_TRUE( Fixture.Probe.Last->bSessionOpen );
    LUMEN_CHECK_TRUE( Fixture.Probe.Last->Technique == ERenderTechnique::Raster );
    LUMEN_CHECK_TRUE( Fixture.Probe.Last->Allows( ERenderTechnique::PathTracing ) );
    LUMEN_CHECK_TRUE( Fixture.Probe.Last->Allows( ERenderTechnique::Raster ) );
}

LUMEN_TEST( RendererTechniqueService, DefaultSessionAllowsOnlyItsStartingTechnique )
{
    FTechniqueFixture Fixture;
    FWorldOwner World = Fixture.CreateWorld();

    FOpenSessionResult Opened = Fixture.Open( World, ERenderTechnique::Raster, ERenderTechniqueMask::None );
    LUMEN_CHECK_HAS_VALUE( Opened );
    LUMEN_CHECK_TRUE( Fixture.Probe.Last->Allows( ERenderTechnique::Raster ) );
    LUMEN_CHECK_FALSE( Fixture.Probe.Last->Allows( ERenderTechnique::PathTracing ) );

    /* The renderer refuses the request, the session carries on unchanged. */
    const UInt32 Announced = Fixture.Probe.AnnouncementCount;
    Fixture.Bus.Send( Topics::Renderer::SetTechnique, FRenderTechniqueRequest{ .Technique = ERenderTechnique::PathTracing } );
    for ( UInt32 Frame = 0U; Frame < 8U; ++Frame )
    {
        Fixture.Pump();
        HAL::FPlatformTime::Sleep( 0.002 );
    }
    LUMEN_CHECK_EQ( Fixture.Probe.AnnouncementCount, Announced );
    LUMEN_CHECK_TRUE( Fixture.Probe.Last->Technique == ERenderTechnique::Raster );
    LUMEN_CHECK_TRUE( Opened->IsActive() );
}

LUMEN_TEST( RendererTechniqueService, TurningLiveSwitchingOffInTheConfigurationKeepsTheStartingTechnique )
{
    FTechniqueFixture Fixture;
    Fixture.Config.RenderingConfig.bAllowLiveTechniqueSwitch = false;
    FWorldOwner World                                        = Fixture.CreateWorld();

    FOpenSessionResult Opened = Fixture.Open( World, ERenderTechnique::Raster, BothTechniques );
    LUMEN_CHECK_HAS_VALUE( Opened );
    LUMEN_CHECK_FALSE( Fixture.Probe.Last->Allows( ERenderTechnique::PathTracing ) );
}

LUMEN_TEST( RendererTechniqueService, AllowingPathTracingWithoutAShaderProviderFailsByName )
{
    Runtime::FEngineConfig Config = FTechniqueFixture::MakeConfig();
    Runtime::FEngineBus Bus;
    Runtime::FEngineWorldModule WorldModule{ Bus };
    Runtime::FEngineRendererModule RendererModule{ Bus, Config };
    LUMEN_CHECK_HAS_VALUE( WorldModule.OnStart() );
    LUMEN_CHECK_HAS_VALUE( RendererModule.OnStart() );

    FWorldDesc WorldDesc;
    WorldDesc.MaxActors = 8ULL;
    WorldDesc.Rendering.Emplace(
        FWorldRenderDesc{ .TransformCapacity = 8ULL, .MeshCapacity = 8ULL, .CameraCapacity = 2ULL, .LightCapacity = 2ULL } );
    auto Created = Bus.Request( Topics::World::Create, WorldDesc );
    LUMEN_CHECK_HAS_VALUE( Created );
    LUMEN_CHECK_HAS_VALUE( *Created );

    const FRenderSessionDesc Desc{
        .World = **Created, .Technique = ERenderTechnique::Raster, .AllowedTechniques = BothTechniques };
    auto Opened = Bus.Request( Topics::Renderer::OpenSession, Desc );
    LUMEN_CHECK_HAS_VALUE( Opened );
    LUMEN_CHECK_HAS_ERROR( *Opened );
    LUMEN_CHECK_EQ( ( *Opened ).Error().Code, ERendererError::ShaderFailed );
}

LUMEN_TEST( RendererTechniqueService, SwitchesToPathTracingAndBackOnTheRenderThread )
{
    FTechniqueFixture Fixture;
    FWorldOwner World = Fixture.CreateWorld();

    FOpenSessionResult Opened = Fixture.Open( World, ERenderTechnique::Raster, BothTechniques );
    LUMEN_CHECK_HAS_VALUE( Opened );

    Fixture.Bus.Send( Topics::Renderer::SetTechnique, FRenderTechniqueRequest{ .Technique   = ERenderTechnique::PathTracing,
                                                                               .PathTracing = { .MaxBounces = 3U } } );
    LUMEN_CHECK_TRUE( Fixture.PumpUntilTechnique( ERenderTechnique::PathTracing ) );
    LUMEN_CHECK_EQ( Fixture.Probe.Last->PathTracing.MaxBounces, 3U );
    LUMEN_CHECK_TRUE( Opened->IsActive() );

    Fixture.Bus.Send( Topics::Renderer::SetTechnique, FRenderTechniqueRequest{ .Technique = ERenderTechnique::Raster } );
    LUMEN_CHECK_TRUE( Fixture.PumpUntilTechnique( ERenderTechnique::Raster ) );

    /* Raster does not forget the budget: the next path tracing switch can reuse it. */
    LUMEN_CHECK_EQ( Fixture.Probe.Last->PathTracing.MaxBounces, 3U );
}

LUMEN_TEST( RendererTechniqueService, ABudgetChangeWhilePathTracingIsAnnouncedAtOnce )
{
    FTechniqueFixture Fixture;
    FWorldOwner World = Fixture.CreateWorld();

    FOpenSessionResult Opened = Fixture.Open( World, ERenderTechnique::PathTracing, ERenderTechniqueMask::None );
    LUMEN_CHECK_HAS_VALUE( Opened );
    LUMEN_CHECK_TRUE( Fixture.Probe.Last->Technique == ERenderTechnique::PathTracing );

    const UInt32 Announced = Fixture.Probe.AnnouncementCount;
    Fixture.Bus.Send( Topics::Renderer::SetTechnique, FRenderTechniqueRequest{ .Technique   = ERenderTechnique::PathTracing,
                                                                               .PathTracing = { .MaxBounces = 2U } } );
    LUMEN_CHECK_EQ( Fixture.Probe.AnnouncementCount, Announced + 1U );
    LUMEN_CHECK_EQ( Fixture.Probe.Last->PathTracing.MaxBounces, 2U );
}

LUMEN_TEST( RendererTechniqueService, ClosingTheSessionAnnouncesItWasClosed )
{
    FTechniqueFixture Fixture;
    FWorldOwner World = Fixture.CreateWorld();

    FOpenSessionResult Opened = Fixture.Open( World, ERenderTechnique::Raster, BothTechniques );
    LUMEN_CHECK_HAS_VALUE( Opened );
    LUMEN_CHECK_TRUE( Fixture.Probe.Last->bSessionOpen );

    Opened->Reset();
    Fixture.Pump();
    LUMEN_CHECK_FALSE( Fixture.Probe.Last->bSessionOpen );
}

} // namespace Lumen
