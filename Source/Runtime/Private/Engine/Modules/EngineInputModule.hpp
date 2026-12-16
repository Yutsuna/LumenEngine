/**
 * @file EngineInputModule.hpp
 * @brief Input action provider: binding registry, axis evaluation and button edges over raw input.
 */

#pragma once

#include <Engine/EngineBus.hpp>
#include <Engine/EngineConfig.hpp>
#include <Engine/EngineModule.hpp>
#include <Errors/RuntimeError.hpp>
#include <Services/InputService.hpp>

#include <Templates/Map.hpp>
#include <Templates/Vector.hpp>

namespace Lumen
{

namespace Runtime
{

    /**
     * @class FEngineInputModule
     * @brief Owns the named action registry and turns raw key state into axis/button publications.
     * @details Action descriptors arrive as borrowed spans and are copied into owned, config-resolved
     *          bindings before the registration reply. Registrations are reference-counted per owning
     *          module and released by UnregisterOwner on module stop. Raw subscriptions are Optional:
     *          in headless runs the module is populated but simply never receives an event, so axes
     *          stay at their published neutral value. A name registered with different resolved
     *          bindings than the stored ones is a wiring error naming both modules. It also
     *          arbitrates input capture: while one module holds it, actions stay neutral, and a
     *          key held across either transition contributes nothing until released.
     */
    class FEngineInputModule final : public FEngineModule
    {
    public:

        FEngineInputModule ( FEngineBus &InBus, const FEngineConfig &InConfig ) noexcept;
        ~FEngineInputModule () noexcept override;

    protected:

        [[nodiscard]] TRuntimeResult<void> OnStartImpl () noexcept override;
        void OnStopImpl () noexcept override;

    private:

        /**
         * INFO: Registry entries keep owned resolved bindings; lookup is a startup-scale linear
         *       scan by name, never a per-frame hash.
         */
        struct FAxisEntry final
        {
            FString Name;
            TVector<EKeys::Type> Left;
            TVector<EKeys::Type> Right;
            TVector<EKeys::Type> Up;
            TVector<EKeys::Type> Down;
            TMap<FString, UInt32> OwnerRefs;
            FInputAxis2D Value{};
        };

        struct FButtonEntry final
        {
            FString Name;
            TVector<EKeys::Type> Keys;
            TMap<FString, UInt32> OwnerRefs;
        };

        [[nodiscard]] TRuntimeResult<void> OnRegisterAxis ( const FBusRequestContext &InContext,
                                                            const FInputAxis2DAction &InAction ) noexcept;
        [[nodiscard]] TRuntimeResult<void> OnRegisterButton ( const FBusRequestContext &InContext,
                                                              const FInputButtonAction &InAction ) noexcept;
        [[nodiscard]] TRuntimeResult<void> OnCapture ( const FBusRequestContext &InContext,
                                                       const FInputCaptureRequest &InRequest ) noexcept;
        void OnReleaseCapture ( const FServiceOwnerRelease &InOwner ) noexcept;
        void OnUnregisterOwner ( const FServiceOwnerRelease &InOwner ) noexcept;
        void OnKeyDown ( const FInputKeyDown &InEvent ) noexcept;
        void OnKeyUp ( const FInputKeyUp &InEvent ) noexcept;

        /** @brief Held and able to drive actions (not latched by capture). */
        [[nodiscard]] Bool IsHeld ( EKeys::Type InKey ) const noexcept;
        [[nodiscard]] Bool IsCaptured () const noexcept;
        void PublishCaptureState () noexcept;
        void RecomputeAxes () noexcept;
        void LogResolvedAxis ( const FAxisEntry &InEntry ) noexcept;
        void LogResolvedButton ( const FButtonEntry &InEntry ) noexcept;

    private:

        /**
         * INFO: A latched key is physically down but was held while input was captured: it
         *       drives no action until its release.
         */
        struct FHeldKey final
        {
            EKeys::Type Key = EKeys::Unknown;
            Bool bLatched   = false;
        };

        const FEngineConfig &Config;
        TVector<FAxisEntry> Axes;
        TVector<FButtonEntry> Buttons;
        TVector<FHeldKey> HeldKeys;
        FString CaptureOwner; /**< Empty when input is not captured. */
    };

} // namespace Runtime

} // namespace Lumen
