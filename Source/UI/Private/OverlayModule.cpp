/**
 * @file OverlayModule.cpp
 * @brief The overlay provider.
 */

#include <OverlayModule.hpp>

#include <OverlayErrorConversion.hpp>

#include <Engine/EnginePlugin.hpp>

#include <Errors/RuntimeErrorConversion.hpp>

#include <Logging/Logger.hpp>

#include <format>

LUMEN_LOG_DEFINE_CATEGORY( LogOverlay, "Overlay" );

/**
 * Private
 */

namespace
{

constexpr Lumen::FStringView OverlayFeatureName = "Overlay";

} // namespace

/**
 * Public
 */

Lumen::UI::FOverlayModule::FOverlayModule ( Runtime::FEngineBus &InBus, const Runtime::FEngineConfig &InConfig ) noexcept
    : FEngineModule( InBus ), Settings( ReadSettings( InConfig, GetName(), ConfigStatus ) )
{
    /* */
}

/**
 * Private
 */

Lumen::UI::FOverlayConfig Lumen::UI::FOverlayModule::ReadSettings ( const Runtime::FEngineConfig &InConfig,
                                                                    const FStringView InPlugin,
                                                                    Runtime::TRuntimeResult<void> &OutStatus ) noexcept
{
    FOverlayConfig Settings;
    OutStatus = Runtime::ReadPluginConfig( InConfig, InPlugin, Settings );
    return Settings;
}

/* */

Lumen::Runtime::TRuntimeResult<void> Lumen::UI::FOverlayModule::OnStartImpl () noexcept
{
    LUMEN_TRY( ConfigStatus );
    if ( not Settings.bEnabled )
    {
        LUMEN_LOG_DISPLAY( LogOverlay, "The overlay is disabled (UI.bEnabled)." );
        return {};
    }

    Advertise( Topics::Overlay::SubmitLayer );
    Advertise( Topics::Overlay::RemoveLayer );
    Subscribe( Topics::Overlay::SubmitLayer, this, &FOverlayModule::OnSubmitLayer );
    Subscribe( Topics::Overlay::RemoveLayer, this, &FOverlayModule::OnRemoveLayer );
    Respond( Topics::Overlay::AcquireFont, this, &FOverlayModule::OnAcquireFont );
    Subscribe( Topics::Frame::PreRender, this, &FOverlayModule::OnPreRender, Runtime::EBusTopicNeed::Optional );

    LUMEN_LOG_DISPLAY( LogOverlay, "Overlay ready." );
    return {};
}

/* */

void Lumen::UI::FOverlayModule::OnStopImpl () noexcept
{
    FeatureHandle.Reset();
    Layers = {};
    Frames.Reset();
    Atlas.Reset();
}

/* */

void Lumen::UI::FOverlayModule::OnSubmitLayer ( const FOverlayLayer &InLayer ) noexcept
{
    if ( bUnavailable or InLayer.Name.empty() ) [[unlikely]]
    {
        return;
    }

    if ( const Runtime::TRuntimeResult<void> Feature = EnsureFeature(); not Feature ) [[unlikely]]
    {
        LUMEN_LOG_ERROR( LogOverlay, "The overlay is unavailable, layers are ignored: {}", Feature.Error().Message );
        bUnavailable = true;
        return;
    }

    Layers.Submit( InLayer );
    bDirty = true;
}

/* */

void Lumen::UI::FOverlayModule::OnRemoveLayer ( const FOverlayLayerRemoval &InRemoval ) noexcept
{
    if ( not Layers.Remove( InRemoval.Name ) )
    {
        return;
    }

    if ( Layers.IsEmpty() )
    {
        /**
         * INFO: The last layer unregisters the feature. The next PreRender still publishes the now-empty frame, so
         *       a feature registered again later starts from nothing instead of replaying the removed layer.
         */
        FeatureHandle.Reset();
    }
    bDirty = true;
}

/* */

Lumen::UI::FOverlayFontResult Lumen::UI::FOverlayModule::OnAcquireFont ( const Runtime::FBusRequestContext & /** InContext */,
                                                                         const FOverlayFontRequest &InRequest ) noexcept
{
    if ( not Settings.bEnabled ) [[unlikely]]
    {
        return MakeUnexpected( Runtime::FRuntimeError{ .Stage   = Runtime::ERuntimeStage::Init,
                                                       .Code    = Runtime::ERuntimeErrorCode::ServiceUnavailable,
                                                       .Message = "The overlay is disabled (UI.bEnabled)." } );
    }
    if ( InRequest.FontPath.empty() )
    {
        return EnsureAtlas();
    }

    /**
     * INFO: A font of the caller's own is baked for it and not retained: the shared atlas stays the configured one.
     */
    LUMEN_EXPECT( Custom, FFontAtlas::Bake( { .FontPath = InRequest.FontPath, .PixelHeight = Settings.FontPixelHeight } ) );
    return MakeShared<const FFontAtlas>( std::move( Custom ) );
}

/* */

void Lumen::UI::FOverlayModule::OnPreRender ( const Runtime::FBusFrameTick & /** InTick */ ) noexcept
{
    if ( bDirty and Frames )
    {
        PublishLayers();
        bDirty = false;
    }
}

/* */

Lumen::Runtime::TRuntimeResult<Lumen::TSharedPtr<const Lumen::UI::FFontAtlas>> Lumen::UI::FOverlayModule::EnsureAtlas () noexcept
{
    if ( Atlas )
    {
        return Atlas;
    }

    LUMEN_EXPECT( Baked, FFontAtlas::Bake( { .FontPath = Settings.FontFile, .PixelHeight = Settings.FontPixelHeight } ) );
    LUMEN_LOG_DISPLAY( LogOverlay, "Font baked: {} glyphs in a {}x{} atlas.", Baked.GetGlyphCount(), Baked.GetWidth(),
                       Baked.GetHeight() );
    Atlas = MakeShared<const FFontAtlas>( std::move( Baked ) );
    return Atlas;
}

/* */

Lumen::Runtime::TRuntimeResult<void> Lumen::UI::FOverlayModule::EnsureFeature () noexcept
{
    if ( FeatureHandle.IsValid() )
    {
        return {};
    }

    LUMEN_EXPECT( BakedAtlas, EnsureAtlas() );

    LUMEN_EXPECT( Shaders, FOverlayRenderFeature::LoadShaders() );

    if ( not Frames )
    {
        Frames = MakeShared<FOverlayRenderFeature::FFrameBuffer>();
    }
    const TSharedPtr<FOverlayRenderFeature> Feature = MakeShared<FOverlayRenderFeature>( Shaders, BakedAtlas, Frames );
    LUMEN_EXPECT( Handle, CallService( Topics::Renderer::AddPostFeature,
                                       FRenderPostFeatureDesc{ .Name    = FString( OverlayFeatureName ),
                                                               .Order   = Settings.PostFeatureOrder,
                                                               .Feature = StaticCastSharedPtr<IRenderFeature>( Feature ) } ) );
    FeatureHandle = std::move( Handle );
    return {};
}

/* */

void Lumen::UI::FOverlayModule::PublishLayers () noexcept
{
    Frames->WriteBuffer( [this] ( FRenderOverlayFrame &OutSlot ) noexcept
    {
        Layers.Merge( OutSlot );
    } );
}

/**
 * Registration
 */

LUMEN_REGISTER_ENGINE_PLUGIN( Lumen::UI::FOverlayModule )
