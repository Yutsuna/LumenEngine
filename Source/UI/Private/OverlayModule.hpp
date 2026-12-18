/**
 * @file OverlayModule.hpp
 * @brief The overlay provider: composites named 2D layers into one post feature of the renderer.
 */

#pragma once

#include <Core/CoreTypes.hpp>

#include <Engine/EngineConfig.hpp>
#include <Engine/EngineModule.hpp>

#include <Errors/RuntimeError.hpp>

#include <Memory/SharedPtr.hpp>

#include <Renderer/Frame/RenderFrameContracts.hpp>

#include <Services/RendererService.hpp>

#include <Templates/Vector.hpp>

#include <OverlayConfig.hpp>
#include <OverlayLayerStack.hpp>

#include <UI/OverlayRenderFeature.hpp>
#include <UI/OverlayService.hpp>

namespace Lumen
{

namespace UI
{

    /**
     * @class FOverlayModule
     * @brief Owns the layers, merges them once per frame and feeds the render thread through a triple buffer.
     * @details Nothing is built until the first layer arrives: a game that never draws an overlay never bakes a
     *          font, compiles a program or registers a post feature. The feature is registered with the first
     *          layer and released with the last; the font is kept for later layers and for Overlay.AcquireFont.
     */
    class FOverlayModule final : public Runtime::FEngineModule
    {
    public:

        FOverlayModule ( Runtime::FEngineBus &InBus, const Runtime::FEngineConfig &InConfig ) noexcept;

    protected:

        [[nodiscard]] Runtime::TRuntimeResult<void> OnStartImpl () noexcept override;
        void OnStopImpl () noexcept override;

    private:

        [[nodiscard]] static FOverlayConfig ReadSettings ( const Runtime::FEngineConfig &InConfig,
                                                           FStringView InPlugin,
                                                           Runtime::TRuntimeResult<void> &OutStatus ) noexcept;

        void OnSubmitLayer ( const FOverlayLayer &InLayer ) noexcept;
        void OnRemoveLayer ( const FOverlayLayerRemoval &InRemoval ) noexcept;
        [[nodiscard]] FOverlayFontResult OnAcquireFont ( const Runtime::FBusRequestContext &InContext,
                                                         const FOverlayFontRequest &InRequest ) noexcept;
        void OnPreRender ( const Runtime::FBusFrameTick &InTick ) noexcept;

        /** @brief Bakes the font when no layer or caller did yet. */
        [[nodiscard]] Runtime::TRuntimeResult<TSharedPtr<const FFontAtlas>> EnsureAtlas () noexcept;

        /** @brief Builds the feature and registers it with the renderer; a no-op while it is registered. */
        [[nodiscard]] Runtime::TRuntimeResult<void> EnsureFeature () noexcept;

        /** @brief Rewrites the writer slot of the mailbox from the layers, in composite order. */
        void PublishLayers () noexcept;

        Runtime::TRuntimeResult<void> ConfigStatus; /**< Declared before Settings, which reports into it. */
        FOverlayConfig Settings;
        FOverlayLayerStack Layers;
        TSharedPtr<const FFontAtlas> Atlas;
        TSharedPtr<FOverlayRenderFeature::FFrameBuffer> Frames;
        FRenderPostFeatureHandle FeatureHandle;
        Bool bDirty       = false;
        Bool bUnavailable = false; /**< The font or the feature failed once: later layers are ignored, silently. */
    };

} // namespace UI

} // namespace Lumen
