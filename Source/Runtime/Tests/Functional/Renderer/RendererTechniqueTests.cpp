/**
 * @file RendererTechniqueTests.cpp
 * @brief Functional tests of the renderer's typed services that change a running session: technique and settings.
 */

#include <Engine/Modules/EngineRendererModule.hpp>
#include <Engine/Modules/EngineShaderModule.hpp>
#include <Engine/Modules/EngineWorldModule.hpp>
#include <HAL/PlatformTime.hpp>
#include <Parser/ParserJSON.hpp>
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
        TOptional<FRenderSettings> Settings;
        UInt32 AnnouncementCount         = 0U;
        UInt32 SettingsAnnouncementCount = 0U;

    protected:

        [[nodiscard]] Runtime::TRuntimeResult<void> OnStartImpl () noexcept override
        {
            Subscribe( Topics::Renderer::TechniqueChanged, this, &FTechniqueProbe::OnChanged, Runtime::EBusTopicNeed::Optional );
            Subscribe( Topics::Renderer::SettingsChanged, this, &FTechniqueProbe::OnSettingsChanged,
                       Runtime::EBusTopicNeed::Optional );
            return {};
        }

    private:

        void OnChanged ( const FRenderTechniqueState &InState ) noexcept
        {
            Last.Emplace( InState );
            ++AnnouncementCount;
        }

        void OnSettingsChanged ( const FRenderSettings &InSettings ) noexcept
        {
            Settings.Emplace( InSettings );
            ++SettingsAnnouncementCount;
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

        [[nodiscard]] FRenderSettings GetSettings ()
        {
            const auto Settings = Bus.Request( Topics::Renderer::GetSettings, FRenderSettingsQuery{} );
            LUMEN_CHECK_HAS_VALUE( Settings );
            return *Settings;
        }

        /** @brief Pumps frames until the reply to GetSettings reports InMethod as the one applied. */
        [[nodiscard]] Bool PumpUntilAntiAliasing ( const EAntiAliasingMethod InMethod ) noexcept
        {
            return PumpUntil( [this, InMethod] () noexcept -> Bool
            {
                const auto State = Bus.Request( Topics::Renderer::GetSettings, FRenderSettingsQuery{} );
                return State and State->ActiveAntiAliasing == InMethod;
            } );
        }

        /** @brief Sends the settings named by a JSON object, as a script does with a table. */
        [[nodiscard]] FSetSettingsResult SetSettings ( const FStringView InFields )
        {
            const Parser::TParseResult<Parser::FParserValue> Fields = Parser::ReadJSON( InFields );
            LUMEN_CHECK_HAS_VALUE( Fields );
            FRenderSettingsPatch Patch;
            LUMEN_CHECK_HAS_VALUE( Parser::Deserialize( *Fields, Patch ) );
            auto Changed = Bus.Request( Topics::Renderer::SetSettings, Patch );
            LUMEN_CHECK_HAS_VALUE( Changed );
            return std::move( *Changed );
        }

        void Pump () noexcept
        {
            Bus.Publish( Topics::Frame::Update, Runtime::FBusFrameTick{ .DeltaSeconds = 1.0 / 60.0 } );
            Bus.Publish( Topics::Frame::PreRender, Runtime::FBusFrameTick{} );
        }

        [[nodiscard]] Bool PumpUntilTechnique ( const ERenderTechnique InTechnique ) noexcept
        {
            return PumpUntil( [this, InTechnique] () noexcept -> Bool
            {
                return Probe.Last and Probe.Last->Technique == InTechnique;
            } );
        }

        /** @brief Pumps frames until InCondition holds, for a bounded time. */
        template <typename TCondition> [[nodiscard]] Bool PumpUntil ( TCondition &&InCondition ) noexcept
        {
            const Float64 Deadline = HAL::FPlatformTime::Seconds() + 20.0;
            while ( HAL::FPlatformTime::Seconds() < Deadline )
            {
                Pump();
                if ( InCondition() )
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

LUMEN_TEST( RendererTechniqueService, AllowingRasterWithoutItsProgramsFailsTheOpenByName )
{
    Runtime::FEngineConfig Config = FTechniqueFixture::MakeConfig();
    Runtime::FEngineBus Bus;
    Runtime::FEngineWorldModule WorldModule{ Bus };
    Runtime::FEngineShaderModule::FConfig ShaderConfig;
    ShaderConfig.SearchRoots = { "NoShadersHere" };
    Runtime::FEngineShaderModule ShaderModule{ Bus, std::move( ShaderConfig ) };
    Runtime::FEngineRendererModule RendererModule{ Bus, Config, nullptr, &ShaderModule };
    LUMEN_CHECK_HAS_VALUE( WorldModule.OnStart() );
    LUMEN_CHECK_HAS_VALUE( ShaderModule.OnStart() );
    LUMEN_CHECK_HAS_VALUE( RendererModule.OnStart() );

    FWorldDesc WorldDesc;
    WorldDesc.MaxActors = 8ULL;
    WorldDesc.Rendering.Emplace(
        FWorldRenderDesc{ .TransformCapacity = 8ULL, .MeshCapacity = 8ULL, .CameraCapacity = 2ULL, .LightCapacity = 2ULL } );
    auto Created = Bus.Request( Topics::World::Create, WorldDesc );
    LUMEN_CHECK_HAS_VALUE( Created );
    LUMEN_CHECK_HAS_VALUE( *Created );

    const FRenderSessionDesc Desc{ .World = **Created, .Technique = ERenderTechnique::Raster };
    const auto Opened = Bus.Request( Topics::Renderer::OpenSession, Desc );
    LUMEN_CHECK_HAS_VALUE( Opened );
    LUMEN_CHECK_HAS_ERROR( *Opened );
    LUMEN_CHECK_TRUE( Opened->Error().Code == ERendererError::ShaderFailed );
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

    const auto PathTracing = Fixture.Bus.Request( Topics::Renderer::SetTechnique,
                                                  FRenderTechniqueRequest{ .Technique = ERenderTechnique::PathTracing } );
    LUMEN_CHECK_HAS_VALUE( PathTracing );
    LUMEN_CHECK_HAS_VALUE( *PathTracing );
    LUMEN_CHECK_TRUE( Fixture.PumpUntilTechnique( ERenderTechnique::PathTracing ) );
    LUMEN_CHECK_TRUE( Opened->IsActive() );

    const auto Raster =
        Fixture.Bus.Request( Topics::Renderer::SetTechnique, FRenderTechniqueRequest{ .Technique = ERenderTechnique::Raster } );
    LUMEN_CHECK_HAS_VALUE( Raster );
    LUMEN_CHECK_HAS_VALUE( *Raster );
    LUMEN_CHECK_TRUE( Fixture.PumpUntilTechnique( ERenderTechnique::Raster ) );
}

LUMEN_TEST( RendererSettingsService, WithoutASessionReadsTheConfigurationAndWritesFail )
{
    Runtime::FEngineConfig Config;
    Config.RenderingConfig.Settings.Image.Exposure = 3.0F;
    Runtime::FEngineBus Bus;
    Runtime::FEngineRendererModule Renderer{ Bus, Config };
    LUMEN_CHECK_HAS_VALUE( Renderer.OnStart() );

    const auto Settings = Bus.Request( Topics::Renderer::GetSettings, FRenderSettingsQuery{} );
    LUMEN_CHECK_HAS_VALUE( Settings );
    LUMEN_CHECK_TRUE( *Settings == Config.RenderingConfig.Settings );

    const auto Changed = Bus.Request( Topics::Renderer::SetSettings, FRenderSettingsPatch{} );
    LUMEN_CHECK_HAS_VALUE( Changed );
    LUMEN_CHECK_HAS_ERROR( *Changed );
    LUMEN_CHECK_EQ( ( *Changed ).Error().Code, ERendererError::NotRunning );
    Renderer.OnStop();
}

LUMEN_TEST( RendererSettingsService, ASessionStartsWithItsOwnSettingsOrTheConfiguredOnes )
{
    FTechniqueFixture Fixture;
    Fixture.Config.RenderingConfig.Settings.PathTracing.MaxBounces = 5U;
    FWorldOwner World                                              = Fixture.CreateWorld();

    FOpenSessionResult Configured = Fixture.Open( World, ERenderTechnique::Raster, ERenderTechniqueMask::None );
    LUMEN_CHECK_HAS_VALUE( Configured );
    LUMEN_CHECK_EQ( Fixture.GetSettings().PathTracing.MaxBounces, 5U );
    LUMEN_CHECK_TRUE( Fixture.Probe.Settings.HasValue() );
    LUMEN_CHECK_EQ( Fixture.Probe.Settings->PathTracing.MaxBounces, 5U );
    Configured->Reset();
    Fixture.Pump();

    const FRenderSessionDesc Desc{ .World    = World,
                                   .Settings = TOptional<FRenderSettings>{ FRenderSettings{ .Image = { .Exposure = 2.0F } } } };
    const auto Opened = Fixture.Bus.Request( Topics::Renderer::OpenSession, Desc );
    LUMEN_CHECK_HAS_VALUE( Opened );
    LUMEN_CHECK_HAS_VALUE( *Opened );
    LUMEN_CHECK_TRUE( Fixture.GetSettings() == *Desc.Settings );
    LUMEN_CHECK_TRUE( *Fixture.Probe.Settings == *Desc.Settings );
}

LUMEN_TEST( RendererSettingsService, TheReplyTellsTheRequestedAntiAliasingFromTheOneApplied )
{
    FTechniqueFixture Fixture;
    FWorldOwner World         = Fixture.CreateWorld();
    FOpenSessionResult Opened = Fixture.Open( World, ERenderTechnique::Raster, BothTechniques );
    LUMEN_CHECK_HAS_VALUE( Opened );
    LUMEN_CHECK_TRUE( Fixture.PumpUntilAntiAliasing( EAntiAliasingMethod::MSAA ) );

    const auto Switched = Fixture.Bus.Request( Topics::Renderer::SetTechnique,
                                               FRenderTechniqueRequest{ .Technique = ERenderTechnique::PathTracing } );
    LUMEN_CHECK_HAS_VALUE( Switched );
    LUMEN_CHECK_HAS_VALUE( *Switched );

    /**
     * INFO: The path tracer rasterizes nothing: the choice is kept and reported, none is applied.
     */
    LUMEN_CHECK_TRUE( Fixture.PumpUntilAntiAliasing( EAntiAliasingMethod::None ) );
    LUMEN_CHECK_EQ( Fixture.GetSettings().AntiAliasing.Method, EAntiAliasingMethod::MSAA );

    LUMEN_CHECK_HAS_VALUE( Fixture.SetSettings( R"({ "AntiAliasing": { "Method": "FXAA" } })" ) );
    LUMEN_CHECK_TRUE( Fixture.PumpUntilAntiAliasing( EAntiAliasingMethod::FXAA ) );
}

LUMEN_TEST( RendererSettingsService, TheWholeReplyOfGetSettingsCanBeSetBack )
{
    FTechniqueFixture Fixture;
    FWorldOwner World         = Fixture.CreateWorld();
    FOpenSessionResult Opened = Fixture.Open( World, ERenderTechnique::Raster, ERenderTechniqueMask::None );
    LUMEN_CHECK_HAS_VALUE( Opened );
    LUMEN_CHECK_TRUE( Fixture.PumpUntilAntiAliasing( EAntiAliasingMethod::MSAA ) );

    const auto State = Fixture.Bus.Request( Topics::Renderer::GetSettings, FRenderSettingsQuery{} );
    LUMEN_CHECK_HAS_VALUE( State );
    FRenderSettingsState Changed = *State;
    Changed.Image.Exposure       = 2.0F;

    const auto Set = Fixture.Bus.Request( Topics::Renderer::SetSettings, FRenderSettingsPatch::From( Changed ) );
    LUMEN_CHECK_HAS_VALUE( Set );
    LUMEN_CHECK_HAS_VALUE( *Set );
    LUMEN_CHECK_EQ( Fixture.GetSettings().Image.Exposure, 2.0F );
}

LUMEN_TEST( RendererSettingsService, APatchChangesOnlyWhatItNamesAndTheNextOneAddsToIt )
{
    FTechniqueFixture Fixture;
    FWorldOwner World         = Fixture.CreateWorld();
    FOpenSessionResult Opened = Fixture.Open( World, ERenderTechnique::Raster, ERenderTechniqueMask::None );
    LUMEN_CHECK_HAS_VALUE( Opened );

    const UInt32 Announced = Fixture.Probe.SettingsAnnouncementCount;
    LUMEN_CHECK_HAS_VALUE( Fixture.SetSettings( R"({ "PathTracing": { "Denoise": { "PassCount": 2 } } })" ) );
    const FSetSettingsResult Changed =
        Fixture.SetSettings( R"({ "Image": { "Exposure": 1.5 }, "AntiAliasing": { "Method": "TAA" } })" );
    LUMEN_CHECK_HAS_VALUE( Changed );

    FRenderSettings Expected;
    Expected.PathTracing.Denoise.PassCount = 2U;
    Expected.Image.Exposure                = 1.5F;
    Expected.AntiAliasing.Method           = EAntiAliasingMethod::TAA;
    LUMEN_CHECK_TRUE( *Changed == Expected );
    LUMEN_CHECK_TRUE( Fixture.GetSettings() == Expected );
    LUMEN_CHECK_TRUE( *Fixture.Probe.Settings == Expected );
    LUMEN_CHECK_EQ( Fixture.Probe.SettingsAnnouncementCount, Announced + 2U );

    /**
     * INFO: Nothing changes: accepted, and not announced again.
     */
    LUMEN_CHECK_HAS_VALUE( Fixture.SetSettings( "{}" ) );
    LUMEN_CHECK_EQ( Fixture.Probe.SettingsAnnouncementCount, Announced + 2U );
}

LUMEN_TEST( RendererSettingsService, ARefusedPatchNamesTheSettingAndChangesNothing )
{
    FTechniqueFixture Fixture;
    FWorldOwner World         = Fixture.CreateWorld();
    FOpenSessionResult Opened = Fixture.Open( World, ERenderTechnique::Raster, ERenderTechniqueMask::None );
    LUMEN_CHECK_HAS_VALUE( Opened );

    const UInt32 Announced = Fixture.Probe.SettingsAnnouncementCount;
    const FSetSettingsResult Refused =
        Fixture.SetSettings( R"({ "Image": { "Exposure": 2.0 }, "PathTracing": { "MaxBounces": 40 } })" );
    LUMEN_CHECK_HAS_ERROR( Refused );
    LUMEN_CHECK_EQ( Refused.Error().Code, ERendererError::InvalidDesc );
    LUMEN_CHECK_TRUE( Refused.Error().Message.contains( "PathTracing.MaxBounces" ) );
    LUMEN_CHECK_TRUE( Refused.Error().Message.contains( "[1, 32]" ) );
    LUMEN_CHECK_TRUE( Fixture.GetSettings() == FRenderSettings{} );
    LUMEN_CHECK_EQ( Fixture.Probe.SettingsAnnouncementCount, Announced );
}

LUMEN_TEST( RendererSettingsService, SettingsOutliveATechniqueSwitchAndGoBackToTheConfigurationAtTheEnd )
{
    FTechniqueFixture Fixture;
    FWorldOwner World         = Fixture.CreateWorld();
    FOpenSessionResult Opened = Fixture.Open( World, ERenderTechnique::PathTracing, BothTechniques );
    LUMEN_CHECK_HAS_VALUE( Opened );
    LUMEN_CHECK_HAS_VALUE( Fixture.SetSettings( R"({ "PathTracing": { "MaxBounces": 3 } })" ) );

    for ( const ERenderTechnique Technique : { ERenderTechnique::Raster, ERenderTechnique::PathTracing } )
    {
        const auto Switched =
            Fixture.Bus.Request( Topics::Renderer::SetTechnique, FRenderTechniqueRequest{ .Technique = Technique } );
        LUMEN_CHECK_HAS_VALUE( Switched );
        LUMEN_CHECK_HAS_VALUE( *Switched );
        LUMEN_CHECK_TRUE( Fixture.PumpUntilTechnique( Technique ) );
        LUMEN_CHECK_EQ( Fixture.GetSettings().PathTracing.MaxBounces, 3U );
    }

    Opened->Reset();
    Fixture.Pump();
    LUMEN_CHECK_TRUE( Fixture.GetSettings() == FRenderSettings{} );
    LUMEN_CHECK_TRUE( *Fixture.Probe.Settings == FRenderSettings{} );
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
