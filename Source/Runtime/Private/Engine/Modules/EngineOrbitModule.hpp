/**
 * @file EngineOrbitModule.hpp
 * @brief Engine orbit camera provider: bus input and window extent wired to the orbit controller.
 */

#pragma once

#include <Camera/OrbitController.hpp>
#include <Engine/EngineBus.hpp>
#include <Engine/EngineConfig.hpp>
#include <Engine/EngineModule.hpp>
#include <Errors/RuntimeError.hpp>

#include <Memory/SharedPtr.hpp>

#include <Services/InputService.hpp>
#include <Services/OrbitService.hpp>
#include <Services/WindowService.hpp>

namespace Lumen
{

namespace Runtime
{

    namespace Internal
    {
        struct FWorldLease;
    }

    /**
     * @class FEngineOrbitModule
     * @brief Owns the orbit controller and maps bus input onto it.
     * @details Subscribes to the input and window extent topics as optional needs (absent when
     *          headless), initializes the orbit camera on the `Orbit.Initialize` request with the
     *          latest known aspect (1:1 until the first extent), then forwards left-button drags —
     *          deltas scaled by `FInputConfig::MouseSensitivity` — wheel zooms and extent aspect
     *          changes to the controller. Exactly one initialization attempt is accepted per run:
     *          after a failed attempt a retry is rejected instead of risking a duplicate camera.
     *          On a successful initialization it retains a copy of the world lease, mirroring the
     *          renderer session, so the controller's world and journal pointers stay valid until this
     *          provider stops; if the owner closes the world meanwhile, forwarding stops.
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

        [[nodiscard]] TRuntimeResult<void> OnInitialize ( const FBusRequestContext &,
                                                          const FOrbitInitializeDesc &InDesc ) noexcept;
        [[nodiscard]] TRuntimeResult<void> OnReset ( const FBusRequestContext &, const FOrbitResetRequest &InRequest ) noexcept;
        [[nodiscard]] Bool HasLiveWorld () const noexcept;
        void OnMouseDown ( const FInputMouseDown &InEvent ) noexcept;
        void OnMouseUp ( const FInputMouseUp &InEvent ) noexcept;
        void OnMouseMove ( const FInputMouseMove &InEvent ) noexcept;
        void OnMouseWheel ( const FInputMouseWheel &InEvent ) noexcept;
        void OnWindowExtent ( const FRenderExtent3D &InExtent ) noexcept;

    private:

        const FEngineConfig &Config;
        FOrbitController Orbit;
        TSharedPtr<Internal::FWorldLease> WorldLease;
        Float32 Aspect            = 1.0F;
        Bool bInitialized         = false;
        Bool bInitializeAttempted = false;
        Bool bDragging            = false;
    };

} // namespace Runtime

} // namespace Lumen
