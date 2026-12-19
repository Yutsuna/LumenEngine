/**
 * @file EngineInputModule.hpp
 * @brief Input action provider: binding registry, axis evaluation and button edges over raw input.
 */

#pragma once

#include <Engine/EngineBus.hpp>
#include <Engine/EngineConfig.hpp>
#include <Engine/EngineModule.hpp>
#include <Engine/Registry/OwnedRegistry.hpp>
#include <Errors/RuntimeError.hpp>
#include <Services/InputService.hpp>

#include <Templates/Vector.hpp>

namespace Lumen
{

namespace Runtime
{

    /**
     * @class FEngineInputModule
     * @brief Owns the named action registry and turns raw key state into axis/button publications.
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
         * INFO: Registry entries keep owned resolved bindings; names and owners live in the registry.
         */
        struct FAxisEntry final
        {
            TVector<EKeys::Type> Left;
            TVector<EKeys::Type> Right;
            TVector<EKeys::Type> Up;
            TVector<EKeys::Type> Down;
            FInputAxis2D Value{};
        };

        struct FButtonEntry final
        {
            TVector<EKeys::Type> Keys;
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
        void LogResolvedAxis ( FStringView InName, const FAxisEntry &InEntry ) noexcept;
        void LogResolvedButton ( FStringView InName, const FButtonEntry &InEntry ) noexcept;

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
        TOwnedRegistry<FAxisEntry> Axes;
        TOwnedRegistry<FButtonEntry> Buttons;
        TVector<FHeldKey> HeldKeys;
        FString CaptureOwner; /**< Empty when input is not captured. */
    };

} // namespace Runtime

} // namespace Lumen
