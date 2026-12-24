/**
 * @file DebugDisplayModuleTests.cpp
 * @brief The debug display between a Debug service, a window and an overlay played by the test, then in a real run.
 */

#include "ViewTestFont.hpp"

#include <Engine/EngineModule.hpp>
#include <Engine/EngineRuntime.hpp>

#include <Parser/ParserPath.hpp>

#include <Services/WindowService.hpp>

#include <Tests/UnitTest.hpp>

#include <UI/ColorTheme.hpp>
#include <UI/OverlayService.hpp>

#include <View/DebugDisplayModule.hpp>

namespace Lumen
{

namespace
{

    /** @brief The rest of the engine as the display sees it: statistics, window, console theme and overlay. */
    class FEngineProbe final : public Runtime::FEngineModule
    {
    public:

        explicit FEngineProbe ( Runtime::FEngineBus &InBus ) noexcept : FEngineModule( InBus, "Probe" )
        {
            Stats.Frame.TickRate.Emplace( 60.0 );
            Stats.Content.Actors.Emplace( 87ULL );
        }

        FDebugStats Stats;
        Bool bRefuseFont = false;

        UInt32 StatsRequests = 0U;
        UInt32 FontRequests  = 0U;
        UInt32 Submissions   = 0U;
        UInt32 Removals      = 0U;
        TOptional<UI::FOverlayLayer> Layer;

        void Display ( const UInt32 InLevel, TVector<FString> InNames = {} ) noexcept
        {
            Publish( Topics::Debug::DisplayChanged, FDebugDisplay{ .Level = InLevel, .Names = std::move( InNames ) } );
        }

        void Sample () noexcept
        {
            Publish( Topics::Debug::Sampled, Stats );
        }

        void ChangeTheme ( const EConsoleTheme InTheme ) noexcept
        {
            Publish( Topics::Console::ThemeChanged, FConsoleThemeChanged{ .Theme = InTheme } );
        }

        void ResizeWindow ( const Int32 InWidth, const Float32 InScale = 1.0F ) noexcept
        {
            ContentScale = InScale;
            Publish( Topics::Window::Metrics, FGenericWindowMetrics{ .LogicalSize = { InWidth, 600 }, .ContentScale = InScale } );
        }

        /** @brief The top right corner of the box, in physical pixels. */
        [[nodiscard]] Float32 GetRight () const
        {
            LUMEN_CHECK_TRUE( Layer.HasValue() );
            return Layer->Frame.Vertices[1ULL].Position.X;
        }

        [[nodiscard]] USize GetVertexCount () const
        {
            LUMEN_CHECK_TRUE( Layer.HasValue() );
            return Layer->Frame.Vertices.size();
        }

    protected:

        [[nodiscard]] Runtime::TRuntimeResult<void> OnStartImpl () noexcept override
        {
            Respond( Topics::Debug::GetStats, this, &FEngineProbe::OnGetStats );
            Respond( Topics::Debug::FindStats, this, &FEngineProbe::OnFindStats );
            Respond( Topics::Overlay::AcquireFont, this, &FEngineProbe::OnAcquireFont );
            Subscribe( Topics::Overlay::SubmitLayer, this, &FEngineProbe::OnSubmitLayer );
            Subscribe( Topics::Overlay::RemoveLayer, this, &FEngineProbe::OnRemoveLayer );
            return {};
        }

    private:

        [[nodiscard]] FDebugStats OnGetStats ( const Runtime::FBusRequestContext &, const FDebugStatsQuery & ) noexcept
        {
            ++StatsRequests;
            return Stats;
        }

        [[nodiscard]] Script::FValue OnFindStats ( const Runtime::FBusRequestContext &,
                                                   const FDebugStatsFilter &InFilter ) noexcept
        {
            Script::FValue Found = Script::FValue::MakeObject();
            for ( const FString &Pattern : InFilter.Names )
            {
                Found.Append( Pattern, Script::FValue::MakeInteger( 1ULL, false ) );
            }
            return Found;
        }

        [[nodiscard]] UI::FOverlayFontResult OnAcquireFont ( const Runtime::FBusRequestContext &,
                                                             const UI::FOverlayFontRequest & )
        {
            ++FontRequests;
            if ( bRefuseFont )
            {
                return Runtime::RuntimeFailure( Runtime::ERuntimeStage::Update, Runtime::ERuntimeErrorCode::WiringError,
                                                "The font is missing." );
            }
            return DevConsole::MakeTestFont( ContentScale, FontRequests );
        }

        void OnSubmitLayer ( const UI::FOverlayLayer &InLayer ) noexcept
        {
            ++Submissions;
            Layer.Emplace( InLayer );
        }

        void OnRemoveLayer ( const UI::FOverlayLayerRemoval &InRemoval ) noexcept
        {
            ++Removals;
            if ( Layer and Layer->Name == InRemoval.Name )
            {
                Layer.Reset();
            }
        }

        Float32 ContentScale = 1.0F;
    };

    /** @brief The probe and the display, started in the order the engine starts them. */
    struct FDisplayFixture
    {
        /** @param InWindowWidth Zero for a headless run, which has no window at all. */
        explicit FDisplayFixture ( const Bool bInConsoleEnabled = true, const Int32 InWindowWidth = 800 )
        {
            Config.PluginConfigs = Parser::FParserValue::MakeObject();
            LUMEN_CHECK_HAS_VALUE( Parser::AssignPath( Config.PluginConfigs, "DevConsole.bEnabled",
                                                       Parser::FParserValue::MakeBool( bInConsoleEnabled ) ) );
            Display = MakeUnique<DevConsole::FDebugDisplayModule>( Bus, Config );
            LUMEN_CHECK_HAS_VALUE( Engine.OnStart() );
            if ( InWindowWidth > 0 )
            {
                Engine.ResizeWindow( InWindowWidth );
            }
            LUMEN_CHECK_HAS_VALUE( Display->OnStart() );
        }

        ~FDisplayFixture ()
        {
            Display->OnStop();
            Engine.OnStop();
        }

        Runtime::FEngineBus Bus;
        Runtime::FEngineConfig Config;
        FEngineProbe Engine{ Bus };
        TUniquePtr<DevConsole::FDebugDisplayModule> Display;
    };

    /** @brief What a real run submitted to the overlay, then removed from it. */
    struct FRunLog final
    {
        TVector<UI::FOverlayLayer> Submitted;
        TVector<FString> Removed;
        Bool bAccepted = false;
    };

    /** @brief A game that plays a window in a headless run, then shows and hides the display through the real service. */
    class FRunDriver final : public Runtime::FEngineModule
    {
    public:

        FRunDriver ( Runtime::FEngineBus &InBus, FRunLog &InOutLog ) noexcept : FEngineModule( InBus, "Driver" ), Log( InOutLog )
        {
            /* */
        }

    protected:

        [[nodiscard]] Runtime::TRuntimeResult<void> OnStartImpl () noexcept override
        {
            Subscribe( Topics::Frame::Update, this, &FRunDriver::OnUpdate );
            Subscribe( Topics::Overlay::SubmitLayer, this, &FRunDriver::OnSubmitLayer );
            Subscribe( Topics::Overlay::RemoveLayer, this, &FRunDriver::OnRemoveLayer );
            return {};
        }

    private:

        void OnUpdate ( const Runtime::FBusFrameTick & ) noexcept
        {
            ++Frame;
            if ( Frame == 2ULL )
            {
                Publish( Topics::Window::Metrics, FGenericWindowMetrics{ .LogicalSize = { 800, 600 } } );
                const auto Reply = CallService( Topics::Debug::DisplayInfo, FDebugDisplay{ .Level = 4U, .Names = {} } );
                Log.bAccepted    = Reply.HasValue() and Reply->Level == 4U;
            }
            else if ( Frame == 5ULL )
            {
                static_cast<void>( CallService( Topics::Debug::DisplayInfo, FDebugDisplay{} ) );
            }
        }

        void OnSubmitLayer ( const UI::FOverlayLayer &InLayer ) noexcept
        {
            Log.Submitted.push_back( InLayer );
        }

        void OnRemoveLayer ( const UI::FOverlayLayerRemoval &InRemoval ) noexcept
        {
            Log.Removed.push_back( InRemoval.Name );
        }

        FRunLog &Log;
        UInt64 Frame = 0ULL;
    };

} // namespace

LUMEN_TEST( FDebugDisplayModule_Level, ZeroCostsNothingAndHidesWhatWasShown )
{
    FDisplayFixture Fixture;
    Fixture.Engine.Display( 0U );
    Fixture.Engine.Sample();
    LUMEN_CHECK_EQ( Fixture.Engine.StatsRequests, 0U );
    LUMEN_CHECK_EQ( Fixture.Engine.FontRequests, 0U );
    LUMEN_CHECK_EQ( Fixture.Engine.Removals, 0U );

    Fixture.Engine.Display( 1U );
    LUMEN_CHECK_TRUE( Fixture.Engine.Layer.HasValue() );
    LUMEN_CHECK_EQ( Fixture.Engine.Layer->Name, "DebugDisplay" );
    LUMEN_CHECK_TRUE( Fixture.Engine.Layer->Order < 1000 );

    Fixture.Engine.Display( 0U, { "Content.Actors" } );
    LUMEN_CHECK_FALSE( Fixture.Engine.Layer.HasValue() );
    Fixture.Engine.Sample();
    LUMEN_CHECK_EQ( Fixture.Engine.Removals, 1U );
    LUMEN_CHECK_EQ( Fixture.Engine.Submissions, 1U );
}

LUMEN_TEST( FDebugDisplayModule_Level, AHigherLevelAndNamesShowMore )
{
    FDisplayFixture Fixture;
    Fixture.Engine.Display( 1U );
    const USize FirstLevel = Fixture.Engine.GetVertexCount();
    Fixture.Engine.Display( 4U );
    const USize LastLevel = Fixture.Engine.GetVertexCount();
    LUMEN_CHECK_TRUE( LastLevel > FirstLevel );
    Fixture.Engine.Display( 4U, { "Memory.ProcessBytes" } );
    LUMEN_CHECK_TRUE( Fixture.Engine.GetVertexCount() > LastLevel );
}

LUMEN_TEST( FDebugDisplayModule_Sample, RedrawsOncePerSampleWithItsValues )
{
    FDisplayFixture Fixture;
    Fixture.Engine.Display( 1U );
    const USize Before = Fixture.Engine.GetVertexCount();

    Fixture.Engine.Stats.Frame.TickRate.Emplace( 12345.0 );
    Fixture.Engine.Sample();
    LUMEN_CHECK_EQ( Fixture.Engine.Submissions, 2U );
    LUMEN_CHECK_TRUE( Fixture.Engine.GetVertexCount() > Before );
    LUMEN_CHECK_EQ( Fixture.Engine.FontRequests, 1U );

    Fixture.Engine.Stats = {};
    Fixture.Engine.Sample();
    LUMEN_CHECK_FALSE( Fixture.Engine.Layer.HasValue() );
}

LUMEN_TEST( FDebugDisplayModule_Window, AHeadlessRunAsksForNothing )
{
    FDisplayFixture Fixture( true, 0 );
    Fixture.Engine.Display( 4U );
    Fixture.Engine.Sample();
    LUMEN_CHECK_EQ( Fixture.Engine.StatsRequests, 0U );
    LUMEN_CHECK_EQ( Fixture.Engine.FontRequests, 0U );
    LUMEN_CHECK_EQ( Fixture.Engine.Submissions, 0U );
}

LUMEN_TEST( FDebugDisplayModule_Window, FollowsItsRightEdgeAndItsContentScale )
{
    FDisplayFixture Fixture;
    Fixture.Engine.Display( 1U );
    const Float32 Gap = 800.0F - Fixture.Engine.GetRight();
    LUMEN_CHECK_TRUE( Gap > 0.0F );

    Fixture.Engine.ResizeWindow( 1200 );
    LUMEN_CHECK_EQ( 1200.0F - Fixture.Engine.GetRight(), Gap );
    LUMEN_CHECK_EQ( Fixture.Engine.FontRequests, 1U );

    Fixture.Engine.ResizeWindow( 1200, 2.0F );
    LUMEN_CHECK_EQ( Fixture.Engine.FontRequests, 2U );
    LUMEN_CHECK_EQ( Fixture.Engine.Layer->FontGeneration, 2ULL );
    LUMEN_CHECK_EQ( 2400.0F - Fixture.Engine.GetRight(), 2.0F * Gap );

    Fixture.Engine.ResizeWindow( 0, 2.0F );
    LUMEN_CHECK_FALSE( Fixture.Engine.Layer.HasValue() );
}

/** NOTE: Hidden, it misses the font of another scale the overlay baked meanwhile; its old atlas would not be drawn. */
LUMEN_TEST( FDebugDisplayModule_Window, AScaleThatCameBackWhileHiddenStillAcquiresTheFontAgain )
{
    FDisplayFixture Fixture;
    Fixture.Engine.Display( 1U );
    Fixture.Engine.Display( 0U );
    Fixture.Engine.ResizeWindow( 800, 2.0F );
    Fixture.Engine.ResizeWindow( 800, 1.0F );
    LUMEN_CHECK_EQ( Fixture.Engine.FontRequests, 1U );

    Fixture.Engine.Display( 1U );
    LUMEN_CHECK_EQ( Fixture.Engine.FontRequests, 2U );
    LUMEN_CHECK_EQ( Fixture.Engine.Layer->FontGeneration, 2ULL );
}

LUMEN_TEST( FDebugDisplayModule_Window, ARefusedFontIsAskedAgainOnlyWhenTheWindowChanges )
{
    FDisplayFixture Fixture;
    Fixture.Engine.bRefuseFont = true;
    Fixture.Engine.Display( 1U );
    Fixture.Engine.Sample();
    LUMEN_CHECK_EQ( Fixture.Engine.FontRequests, 1U );
    LUMEN_CHECK_EQ( Fixture.Engine.Submissions, 0U );

    Fixture.Engine.bRefuseFont = false;
    Fixture.Engine.ResizeWindow( 900 );
    LUMEN_CHECK_EQ( Fixture.Engine.FontRequests, 2U );
    LUMEN_CHECK_TRUE( Fixture.Engine.Layer.HasValue() );
}

LUMEN_TEST( FDebugDisplayModule_Theme, FollowsTheConsoleWithoutAcquiringTheFontAgain )
{
    FDisplayFixture Fixture;
    Fixture.Engine.Display( 1U );
    const Maths::FColor Latte = Fixture.Engine.Layer->Frame.Vertices[0ULL].Color;
    LUMEN_CHECK_TRUE( Latte == UI::Themes::CatppuccinLatte.Background.WithAlpha( Latte.W ).Premultiplied() );
    LUMEN_CHECK_TRUE( Latte.W > 0.0F and Latte.W < 1.0F );

    Fixture.Engine.ChangeTheme( EConsoleTheme::Mocha );
    const Maths::FColor Mocha = Fixture.Engine.Layer->Frame.Vertices[0ULL].Color;
    LUMEN_CHECK_TRUE( Mocha == UI::Themes::CatppuccinMocha.Background.WithAlpha( Mocha.W ).Premultiplied() );
    LUMEN_CHECK_EQ( Fixture.Engine.FontRequests, 1U );
}

LUMEN_TEST( FDebugDisplayModule_Lifetime, NeedsNoConsoleAndLeavesNothingBehind )
{
    FDisplayFixture Fixture( false );
    Fixture.Engine.Display( 1U );
    LUMEN_CHECK_TRUE( Fixture.Engine.Layer.HasValue() );
    Fixture.Display->OnStop();
    LUMEN_CHECK_FALSE( Fixture.Engine.Layer.HasValue() );
}

LUMEN_TEST( FDebugDisplayModule_Run, TheRealServiceShowsThenHidesItUnderTheConsole )
{
    Runtime::FEngineConfig Config;
    Config.RuntimeConfig.bHeadless      = true;
    Config.RuntimeConfig.MaxFrames      = 8ULL;
    Config.RenderingConfig.MaxFrameRate = 0U;

    FRunLog Log;
    Runtime::FEngineRuntime Engine( std::move( Config ) );
    LUMEN_CHECK_HAS_VALUE( Engine.AddModule( MakeUnique<FRunDriver>( Engine.GetBus(), Log ) ) );
    LUMEN_CHECK_HAS_VALUE( Engine.Run() );

    LUMEN_CHECK_TRUE( Log.bAccepted );
    LUMEN_CHECK_FALSE( Log.Submitted.empty() );
    LUMEN_CHECK_EQ( Log.Submitted.front().Name, "DebugDisplay" );
    LUMEN_CHECK_TRUE( Log.Submitted.front().Order < 1000 );
    LUMEN_CHECK_EQ( Log.Removed.size(), 1ULL );
    LUMEN_CHECK_EQ( Log.Removed.front(), "DebugDisplay" );
}

} // namespace Lumen
