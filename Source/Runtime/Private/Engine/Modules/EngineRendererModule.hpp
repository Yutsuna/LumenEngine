/**
 * @file EngineRendererModule.hpp
 * @brief Renderer provider implementing sessions, resize and status through service topics.
 */

#pragma once

#include <Engine/EngineBus.hpp>
#include <Engine/EngineConfig.hpp>
#include <Engine/EngineModule.hpp>
#include <Engine/Modules/EngineAssetRegistry.hpp>
#include <Errors/RuntimeError.hpp>

#include <HAL/NativeWindowHandles.hpp>

#include <Maths/Vec.hpp>
#include <Memory/SharedPtr.hpp>

#include <Templates/Optional.hpp>
#include <Templates/Vector.hpp>

#include <Renderer/Execution/RenderFrameTypes.hpp>

#include <Services/RendererService.hpp>
#include <Services/WindowService.hpp>

namespace Lumen
{

namespace Runtime
{
    class FEngineRendererModule final : public FEngineModule
    {
    public:

        FEngineRendererModule ( FEngineBus &InBus, const FEngineConfig &InConfig ) noexcept;
        ~FEngineRendererModule () noexcept override;

    protected:

        [[nodiscard]] TRuntimeResult<void> OnStartImpl () noexcept override;
        void OnStopImpl () noexcept override;

    private:

        static constexpr Float64 JoinWarningSeconds = 0.1;

        void OnTickPreRender ( const FBusFrameTick &InTick ) noexcept;
        void OnWindowState ( const FNativeWindowHandles &InHandles ) noexcept;
        [[nodiscard]] FOpenSessionResult OnOpenSession ( const FBusRequestContext &, const FRenderSessionDesc &InDesc ) noexcept;
        [[nodiscard]] FCreateGeometryResult OnCreateGeometry ( const FBusRequestContext &, const FGeometryDesc &InDesc ) noexcept;
        [[nodiscard]] FCreateMaterialResult OnCreateMaterial ( const FBusRequestContext &InContext,
                                                               const FMaterialDesc &InDesc ) noexcept;
        [[nodiscard]] FResizeResult OnRequestResize ( const FBusRequestContext &, const FRenderExtent3D &InExtent ) noexcept;
        [[nodiscard]] FResizeResult FlushPendingResize ( Internal::FRenderSessionState &InState ) noexcept;
        void FlushPendingFrame ( Internal::FRenderSessionState &InState ) const noexcept;
        void PublishStatusIfChanged ( Internal::FRenderSessionState &InState ) noexcept;
        void DrainRetiredAssets () noexcept;
        void PublishAssetFailures ( Internal::FRenderSessionState &InState ) noexcept;
        void CloseSession ( Internal::FRenderSessionState &InState ) noexcept;

    private:

        const FEngineConfig &Config;
        TOptional<FNativeWindowHandles> NativeWindow;
        FRenderExtent3D Extent;
        TSharedPtr<Internal::FRenderSessionState> ActiveSession;
        FEngineAssetRegistry AssetRegistry;
    };

} // namespace Runtime

} // namespace Lumen
