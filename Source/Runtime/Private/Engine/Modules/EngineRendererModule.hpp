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

        /**
         * @struct FPendingGeometry
         * @brief Geometry copied at RegisterGeometry time, registered on the next session open.
         */
        struct FPendingGeometry final
        {
            FRenderAssetId Id;
            TVector<Maths::FVec3f> Positions;
            TVector<Maths::FVec3f> Colors;
            TVector<UInt32> Indices;
        };

        static constexpr Float64 JoinWarningSeconds = 0.1;

        void OnTickPreRender ( const FBusFrameTick &InTick ) noexcept;
        void OnWindowState ( const FNativeWindowHandles &InHandles ) noexcept;
        [[nodiscard]] FOpenSessionResult OnOpenSession ( const FBusRequestContext &, const FRenderSessionDesc &InDesc ) noexcept;
        [[nodiscard]] FRegisterGeometryResult OnRegisterGeometry ( const FBusRequestContext &,
                                                                   const FRenderGeometryAssetDesc &InDesc ) noexcept;
        [[nodiscard]] FResizeResult OnRequestResize ( const FBusRequestContext &, const FRenderExtent3D &InExtent ) noexcept;
        [[nodiscard]] FResizeResult FlushPendingResize ( Internal::FRenderSessionState &InState ) noexcept;
        void FlushPendingFrame ( Internal::FRenderSessionState &InState ) const noexcept;
        void PublishStatusIfChanged ( Internal::FRenderSessionState &InState ) noexcept;
        void CloseSession ( Internal::FRenderSessionState &InState ) noexcept;

    private:

        const FEngineConfig &Config;
        TOptional<FNativeWindowHandles> NativeWindow;
        FRenderExtent3D Extent;
        TSharedPtr<Internal::FRenderSessionState> ActiveSession;
        TVector<FPendingGeometry> PendingGeometries;
    };

} // namespace Runtime

} // namespace Lumen
