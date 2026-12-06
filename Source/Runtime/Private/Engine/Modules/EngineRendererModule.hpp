/**
 * @file EngineRendererModule.hpp
 * @brief Renderer provider implementing sessions, resize and status through service topics.
 */

#pragma once

#include <Engine/EngineBus.hpp>
#include <Engine/EngineConfig.hpp>
#include <Engine/EngineModule.hpp>
#include <Errors/RuntimeError.hpp>
#include <HAL/NativeWindowHandles.hpp>
#include <Memory/SharedPtr.hpp>
#include <Renderer/Execution/RenderFrameTypes.hpp>
#include <Services/RendererService.hpp>
#include <Services/WindowService.hpp>
#include <Templates/Optional.hpp>

namespace Lumen
{

namespace Runtime
{
    class FEngineRendererModule : public FEngineModule
    {
    public:

        FEngineRendererModule ( FEngineBus &InBus, const FEngineConfig &InConfig ) noexcept;
        ~FEngineRendererModule () noexcept override;

        [[nodiscard]] TRuntimeResult<void> OnStart () noexcept override;
        void OnStop () noexcept override;

        static constexpr Float64 JoinWarningSeconds = 0.1;

    private:

        void OnTickPreRender ( const FBusFrameTick &InTick ) noexcept;
        void OnWindowState ( const FNativeWindowHandles &InHandles ) noexcept;
        [[nodiscard]] FOpenSessionResult OnOpenSession ( const FRenderSessionDesc &InDesc ) noexcept;
        [[nodiscard]] FResizeResult OnRequestResize ( const FRenderExtent3D &InExtent ) noexcept;
        void CloseSession ( Internal::FRenderSessionState &InState ) noexcept;

    private:

        const FEngineConfig &Config;
        TOptional<FNativeWindowHandles> NativeWindow;
        FRenderExtent3D Extent;
        TSharedPtr<Internal::FRenderSessionState> ActiveSession;
        friend class Lumen::FRenderSession;
    };

} // namespace Runtime

} // namespace Lumen
