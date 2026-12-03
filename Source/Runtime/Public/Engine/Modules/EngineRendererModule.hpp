/**
 * @file EngineRendererModule.hpp
 * @brief Renderer provider: advertises state/status topics, responds to session/resize requests.
 */

#pragma once

#include <RuntimeExport.hpp>

#include <Execution/RenderSurfaceDesc.hpp>

#include <Engine/EngineBus.hpp>
#include <Engine/EngineModule.hpp>
#include <Errors/RuntimeError.hpp>

#include <Launch/LaunchEngineConfig.hpp>

#include <Maths/Vec.hpp>
#include <Memory/SharedPtr.hpp>
#include <Templates/Optional.hpp>

#include <Services/RendererService.hpp>
#include <Services/WindowService.hpp>

namespace Lumen
{

namespace Runtime
{

    /**
     * @class FEngineRendererModule
     * @brief No FDependencies: the window is an Optional model subscription; worlds are self-contained
     *        FWorldHandle values carried by the request. Shutdown blocks until the render worker is joined.
     */
    class RUNTIME_EXPORT FEngineRendererModule : public FEngineModule
    {
    public:

        FEngineRendererModule ( FEngineBus &InBus, const Launch::FLaunchEngineConfig &InConfig ) noexcept;
        ~FEngineRendererModule () noexcept override;

    public:

        [[nodiscard]] TRuntimeResult<void> OnStart () noexcept override;
        void OnStop () noexcept override;

        static constexpr Float64 JoinWarningSeconds = 0.1;

    private:

        void OnTickPreRender ( const FBusFrameTick &InTick ) noexcept;
        void OnWindowState ( const FWindowState &InState ) noexcept;

        [[nodiscard]] FOpenSessionResult OnOpenSession ( const FRenderSessionDesc &InDesc ) noexcept;
        [[nodiscard]] FResizeResult OnRequestResize ( const Maths::FVec2i &InExtent ) noexcept;

        void CloseSession ( Internal::FRenderSessionState &InState ) noexcept;
        void PublishState () noexcept;

    private:

        const Launch::FLaunchEngineConfig *Config = nullptr;     /**< Engine configuration */
        FRenderSurfaceDesc Surface;                              /**< Render surface description */
        FString Backend = "auto";                                /**< Render backend */
        TOptional<FWindowState> Window;                          /**< Window state. Not set = headless */
        TSharedPtr<Internal::FRenderSessionState> ActiveSession; /**< Active render session */

        friend class FRenderSession;
    };

} // namespace Runtime

} // namespace Lumen
