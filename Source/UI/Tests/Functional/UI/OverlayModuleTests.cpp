/**
 * @file OverlayModuleTests.cpp
 * @brief The overlay plugin inside a real headless run: lazy registration of its post feature, font access, config.
 */

#include <Engine/EngineModule.hpp>
#include <Engine/EngineRuntime.hpp>

#include <Parser/ParserPath.hpp>

#include <Renderer/Execution/RenderFeature.hpp>

#include <Services/RendererService.hpp>

#include <Tests/UnitTest.hpp>

#include <UI/FontAtlas.hpp>
#include <UI/OverlayBuilder.hpp>
#include <UI/OverlayService.hpp>

namespace Lumen
{

namespace
{

    /** @brief Feature of the probe: it only occupies a name among the post features. */
    class FProbeFeature final : public IRenderFeature
    {
    public:

        FRenderExtensionExpected Initialize ( IRenderFeatureHost & /** InHost */,
                                              const FRenderExtent3D & /** InExtent */ ) noexcept override
        {
            return {};
        }

        FRenderExtensionExpected Record ( const FRenderFrameExtensionContext & /** InContext */ ) noexcept override
        {
            return {};
        }
    };

    /** @brief What the driver saw; owned by the test because the Runtime destroys its modules when the run ends. */
    struct FDriverLog final
    {
        Bool bFontAcquired        = false;
        Bool bBadFontRefused      = false;
        Bool bFontUnavailable     = false;
        Float32 FontAdvance       = 0.0F;
        Bool bNameTakenWhileShown = false;
        Bool bNameFreeWhenRemoved = false;
        Bool bNameTakenAgain      = false;
        Bool bProbed              = false;
    };

    /** @brief A client module showing and hiding a layer, and probing whether the overlay's post feature is registered. */
    class FDriverModule final : public Runtime::FEngineModule
    {
    public:

        FDriverModule ( Runtime::FEngineBus &InBus, FDriverLog &InOutLog ) noexcept
            : FEngineModule( InBus, "Driver" ), Log( InOutLog )
        {
            /* */
        }

    protected:

        [[nodiscard]] Runtime::TRuntimeResult<void> OnStartImpl () noexcept override
        {
            Subscribe( Topics::Frame::Update, this, &FDriverModule::OnUpdate );
            return {};
        }

    private:

        void Show () noexcept
        {
            if ( not Font.Atlas )
            {
                return;
            }
            UI::FOverlayBuilder Builder( Font );
            Builder.AddRect( { 0.0F, 0.0F }, { 10.0F, 10.0F }, { 1.0F, 1.0F, 1.0F, 1.0F } );
            Send(
                Topics::Overlay::SubmitLayer,
                UI::FOverlayLayer{ .Name = "Test", .Order = 0, .FontGeneration = Font.Generation, .Frame = Builder.GetFrame() } );
        }

        /** @return True when the name "Overlay" is already held by a live post feature. */
        [[nodiscard]] Bool OverlayNameIsTaken () noexcept
        {
            const TSharedPtr<FProbeFeature> Probe = MakeShared<FProbeFeature>();
            auto Reply = Request( Topics::Renderer::AddPostFeature,
                                  FRenderPostFeatureDesc{
                                      .Name = "Overlay", .Order = 0, .Feature = StaticCastSharedPtr<IRenderFeature>( Probe ) } );
            return Reply and not Reply->HasValue();
        }

        void OnUpdate ( const Runtime::FBusFrameTick & /** InTick */ ) noexcept
        {
            ++Frame;
            if ( Frame == 1ULL )
            {
                auto Acquired = Request( Topics::Overlay::AcquireFont, UI::FOverlayFontRequest{} );
                if ( Acquired and Acquired->HasValue() and ( *Acquired )->Atlas )
                {
                    Font              = **Acquired;
                    Log.bFontAcquired = true;
                    Log.FontAdvance   = Font.Advance;
                }
                Log.bFontUnavailable = not Acquired;

                auto Bad =
                    Request( Topics::Overlay::AcquireFont, UI::FOverlayFontRequest{ .FontPath = "Lumen/Fonts/Missing.ttf" } );
                Log.bBadFontRefused = Bad and not Bad->HasValue();
                Show();
            }
            else if ( Frame == 3ULL )
            {
                Log.bProbed              = true;
                Log.bNameTakenWhileShown = OverlayNameIsTaken();
                if ( Font.Atlas )
                {
                    Send( Topics::Overlay::RemoveLayer, UI::FOverlayLayerRemoval{ .Name = "Test" } );
                }
            }
            else if ( Frame == 5ULL )
            {
                Log.bNameFreeWhenRemoved = not OverlayNameIsTaken();
            }
            else if ( Frame == 7ULL )
            {
                Show();
            }
            else if ( Frame == 9ULL )
            {
                Log.bNameTakenAgain = OverlayNameIsTaken();
            }
        }

        FDriverLog &Log;
        UI::FOverlayFont Font;
        UInt64 Frame = 0ULL;
    };

    [[nodiscard]] Runtime::FEngineConfig MakeConfig ( const Bool bEnabled )
    {
        Runtime::FEngineConfig Config;
        Config.RuntimeConfig.bHeadless      = true;
        Config.RuntimeConfig.MaxFrames      = 12ULL;
        Config.RenderingConfig.MaxFrameRate = 0U;
        Config.PluginConfigs                = Parser::FParserValue::MakeObject();
        LUMEN_CHECK_HAS_VALUE(
            Parser::AssignPath( Config.PluginConfigs, "UI.bEnabled", Parser::FParserValue::MakeBool( bEnabled ) ) );
        return Config;
    }

} // namespace

LUMEN_TEST( OverlayModule, TheFeatureIsRegisteredWithTheFirstLayerAndReleasedWithTheLast )
{
    FDriverLog Log;
    Runtime::FEngineRuntime Engine( MakeConfig( true ) );
    LUMEN_CHECK_HAS_VALUE( Engine.AddModule( MakeUnique<FDriverModule>( Engine.GetBus(), Log ) ) );
    LUMEN_CHECK_HAS_VALUE( Engine.Run() );

    LUMEN_CHECK_TRUE( Log.bFontAcquired );
    LUMEN_CHECK_TRUE( Log.FontAdvance > 0.0F );
    LUMEN_CHECK_TRUE( Log.bBadFontRefused );
    LUMEN_CHECK_TRUE( Log.bNameTakenWhileShown );
    LUMEN_CHECK_TRUE( Log.bNameFreeWhenRemoved );
    LUMEN_CHECK_TRUE( Log.bNameTakenAgain );
}

LUMEN_TEST( OverlayModule, ADisabledOverlayAnswersNothingAndRegistersNothing )
{
    FDriverLog Log;
    Runtime::FEngineRuntime Engine( MakeConfig( false ) );
    LUMEN_CHECK_HAS_VALUE( Engine.AddModule( MakeUnique<FDriverModule>( Engine.GetBus(), Log ) ) );
    LUMEN_CHECK_HAS_VALUE( Engine.Run() );

    LUMEN_CHECK_FALSE( Log.bFontAcquired );
    LUMEN_CHECK_TRUE( Log.bFontUnavailable );
    LUMEN_CHECK_FALSE( Log.bNameTakenWhileShown );
}

} // namespace Lumen
