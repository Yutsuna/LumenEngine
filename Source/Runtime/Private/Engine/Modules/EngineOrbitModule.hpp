/**
 * @file EngineOrbitModule.hpp
 * @brief Engine orbit camera provider: instanced cameras driven by bus input and window extent.
 */

#pragma once

#include <Camera/OrbitController.hpp>
#include <Engine/EngineBus.hpp>
#include <Engine/EngineConfig.hpp>
#include <Engine/EngineModule.hpp>
#include <Errors/RuntimeError.hpp>

#include <Memory/SharedPtr.hpp>
#include <Templates/Map.hpp>

#include <Services/InputService.hpp>
#include <Services/OrbitService.hpp>
#include <Services/WindowService.hpp>

namespace Lumen
{

namespace Runtime
{

    namespace Internal
    {

        struct FOrbitLeaseState;
        struct FWorldLease;

    } // namespace Internal

    /**
     * @class FEngineOrbitModule
     * @brief Owns every live orbit controller and maps bus input onto them.
     * @details Subscribes to the input and window extent topics as optional needs (absent when
     *          headless). Instances are created by Orbit.Create, keyed by strong id, and every
     *          instance retains its world lease so the controller's world and journal pointers
     *          stay valid until the instance retires. Drag, wheel and extent changes broadcast
     *          to all instances whose world is still live; a closed world stops its instances'
     *          forwarding only. While input is captured, drag and wheel are ignored. Released instances are drained (camera
     * destroyed while the world lives) at the head of every handler and at stop: an instance released with no subsequent event
     * survives until then, bounded by the provider lifetime.
     */
    class FEngineOrbitModule final : public FEngineModule
    {
    public:

        FEngineOrbitModule ( FEngineBus &InBus, const FEngineConfig &InConfig ) noexcept;
        ~FEngineOrbitModule () noexcept override;

    protected:

        [[nodiscard]] TRuntimeResult<void> OnStartImpl () noexcept override;
        void OnStopImpl () noexcept override;

    private:

        struct FOrbitInstance final
        {
            FOrbitController Orbit;
            TSharedPtr<Internal::FWorldLease> WorldLease;
            TSharedPtr<Internal::FOrbitLeaseState> LeaseState;
            Float32 AppliedAspect = 1.0F;
        };

        [[nodiscard]] TRuntimeResult<FOrbitHandle> OnCreate ( const FBusRequestContext &, const FOrbitDesc &InDesc ) noexcept;
        void OnReset ( const FOrbitResetRequest &InRequest ) noexcept;
        [[nodiscard]] Bool HasLiveWorld ( const FOrbitInstance &InInstance ) const noexcept;
        void ApplyPendingAspects () noexcept;
        void OnFrameUpdate ( const FBusFrameTick & ) noexcept;
        void DrainReleasedInstances () noexcept;
        void DestroyInstanceCamera ( FOrbitInstance &InOutInstance ) noexcept;
        void OnMouseDown ( const FInputMouseDown &InEvent ) noexcept;
        void OnMouseUp ( const FInputMouseUp &InEvent ) noexcept;
        void OnMouseMove ( const FInputMouseMove &InEvent ) noexcept;
        void OnMouseWheel ( const FInputMouseWheel &InEvent ) noexcept;
        void OnFocusChanged ( const FInputFocusChanged &InEvent ) noexcept;
        void OnCaptureChanged ( const FInputCaptureState &InState ) noexcept;
        void OnWindowExtent ( const FRenderExtent3D &InExtent ) noexcept;

    private:

        const FEngineConfig &Config;
        TMap<FOrbitId, FOrbitInstance> Instances;
        UInt64 NextOrbitId = 1ULL;
        Float32 Aspect     = 1.0F;
        Bool bDragging     = false;
        Bool bCaptured     = false;
    };

} // namespace Runtime

} // namespace Lumen
