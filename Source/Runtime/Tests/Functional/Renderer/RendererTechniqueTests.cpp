/**
 * @file RendererTechniqueTests.cpp
 * @brief Functional tests of the renderer's typed live-technique service.
 */

#include <Engine/Modules/EngineRendererModule.hpp>
#include <Engine/Modules/EngineShaderModule.hpp>
#include <Engine/Modules/EngineWorldModule.hpp>
#include <HAL/PlatformTime.hpp>
#include <Tests/UnitTest.hpp>

namespace Lumen
{

namespace
{

    constexpr ERenderTechniqueMask BothTechniques = ERenderTechniqueMask::Raster | ERenderTechniqueMask::PathTracing;

    class FTechniqueProbe final : public Runtime::FEngineModule
    {
    public:

        explicit FTechniqueProbe ( Runtime::FEngineBus &InBus ) noexcept : FEngineModule( InBus, "Probe" )
        {
            /* */
        }

        TOptional<FRenderTechniqueState> Last;
        UInt32 AnnouncementCount = 0U;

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

} // namespace

LUMEN_TEST( RendererTechniqueService, WithoutASessionReadsDefaultsAndWritesFail )
{
    Runtime::FEngineConfig Config;
    Runtime::FEngineBus Bus;
    Runtime::FEngineRendererModule Renderer{ Bus, Config };
    LUMEN_CHECK_HAS_VALUE( Renderer.OnStart() );

    const auto State = Bus.Request( Topics::Renderer::GetTechnique, FRenderTechniqueQuery{} );
    LUMEN_CHECK_HAS_VALUE( State );
    LUMEN_CHECK_FALSE( State->bSessionOpen );

    const auto Changed =
        Bus.Request( Topics::Renderer::SetTechnique, FRenderTechniqueRequest{ .Technique = ERenderTechnique::PathTracing } );
    LUMEN_CHECK_HAS_VALUE( Changed );
    LUMEN_CHECK_HAS_ERROR( *Changed );
    LUMEN_CHECK_EQ( ( *Changed ).Error().Code, ERendererError::NotRunning );
    Renderer.OnStop();
}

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

    const auto State = Fixture.Bus.Request( Topics::Renderer::GetTechnique, FRenderTechniqueQuery{} );
    LUMEN_CHECK_HAS_VALUE( State );
    LUMEN_CHECK_TRUE( State->Technique == ERenderTechnique::Raster );
}

LUMEN_TEST( RendererTechniqueService, DefaultSessionAllowsOnlyItsStartingTechnique )
{
    FTechniqueFixture Fixture;
    FWorldOwner World = Fixture.CreateWorld();

    FOpenSessionResult Opened = Fixture.Open( World, ERenderTechnique::Raster, ERenderTechniqueMask::None );
    LUMEN_CHECK_HAS_VALUE( Opened );
    LUMEN_CHECK_TRUE( Fixture.Probe.Last->Allows( ERenderTechnique::Raster ) );
    LUMEN_CHECK_FALSE( Fixture.Probe.Last->Allows( ERenderTechnique::PathTracing ) );

    const UInt32 Announced = Fixture.Probe.AnnouncementCount;
    const auto Refused     = Fixture.Bus.Request( Topics::Renderer::SetTechnique,
                                                  FRenderTechniqueRequest{ .Technique = ERenderTechnique::PathTracing } );
    LUMEN_CHECK_HAS_VALUE( Refused );
    LUMEN_CHECK_HAS_ERROR( *Refused );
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

    const auto PathTracing =
        Fixture.Bus.Request( Topics::Renderer::SetTechnique, FRenderTechniqueRequest{ .Technique = ERenderTechnique::PathTracing,
                                                                                      .PathTracing = { .MaxBounces = 3U } } );
    LUMEN_CHECK_HAS_VALUE( PathTracing );
    LUMEN_CHECK_HAS_VALUE( *PathTracing );
    LUMEN_CHECK_TRUE( Fixture.PumpUntilTechnique( ERenderTechnique::PathTracing ) );
    LUMEN_CHECK_EQ( Fixture.Probe.Last->PathTracing.MaxBounces, 3U );
    LUMEN_CHECK_TRUE( Opened->IsActive() );

    const auto Raster =
        Fixture.Bus.Request( Topics::Renderer::SetTechnique, FRenderTechniqueRequest{ .Technique = ERenderTechnique::Raster } );
    LUMEN_CHECK_HAS_VALUE( Raster );
    LUMEN_CHECK_HAS_VALUE( *Raster );
    LUMEN_CHECK_TRUE( Fixture.PumpUntilTechnique( ERenderTechnique::Raster ) );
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
    const auto Changed =
        Fixture.Bus.Request( Topics::Renderer::SetTechnique, FRenderTechniqueRequest{ .Technique = ERenderTechnique::PathTracing,
                                                                                      .PathTracing = { .MaxBounces = 2U } } );
    LUMEN_CHECK_HAS_VALUE( Changed );
    LUMEN_CHECK_HAS_VALUE( *Changed );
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
