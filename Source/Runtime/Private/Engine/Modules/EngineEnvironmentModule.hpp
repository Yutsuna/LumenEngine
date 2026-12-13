/**
 * @file EngineEnvironmentModule.hpp
 * @brief Engine environment provider: authored sky/sun/clock instances driven by bus rates.
 */

#pragma once

#include <Engine/EngineBus.hpp>
#include <Engine/EngineModule.hpp>
#include <Errors/RuntimeError.hpp>

#include <HAL/Generic/GenericTime.hpp>
#include <Memory/SharedPtr.hpp>
#include <Templates/Map.hpp>
#include <Templates/Optional.hpp>

#include <Services/EnvironmentService.hpp>

namespace Lumen
{

namespace Runtime
{

    namespace Internal
    {

        struct FEnvironmentLeaseState;
        struct FWorldLease;

    } // namespace Internal

    /**
     * @class FEngineEnvironmentModule
     * @brief Owns every live environment instance and maps bus commands onto the render state.
     * @details Instances are created by Environment.Create, keyed by strong id, one per world.
     *          Held Drive rates and the authored drift integrate the clock, cloud coverage and
     *          wind offset on Frame.Update; every real change publishes RenderStateChanged
     *          synchronously (generation from one provider-wide monotonic counter, bumped only
     *          on actual change). Released instances drain at the head of every handler: when
     *          the last instance of a world retires, the default daylight state is published
     *          for that world. The renderer provider pulls the current state at session open
     *          through GetRenderEnvironment.
     */
    class FEngineEnvironmentModule final : public FEngineModule
    {
    public:

        explicit FEngineEnvironmentModule ( FEngineBus &InBus ) noexcept;
        ~FEngineEnvironmentModule () noexcept override;

        /**
         * @brief Returns the current render state of one world, if a live instance covers it.
         * @details Pull path for the renderer provider at session open; the bus event stream
         *          alone cannot seed a session (no retention, single-slot latest only).
         */
        [[nodiscard]] TOptional<FRenderEnvironment> GetRenderEnvironment ( UInt64 InWorldId ) const noexcept;

    protected:

        [[nodiscard]] TRuntimeResult<void> OnStartImpl () noexcept override;
        void OnStopImpl () noexcept override;

    private:

        struct FEnvironmentInstance final
        {
            FEnvironmentDesc OriginalDesc;
            HAL::FTimeOfDay Clock;
            Float32 CloudCoverage   = 0.4F;
            Float32 TimeRate        = 0.0F; /**< Held drive rates (hours/sec, coverage/sec). */
            Float32 CloudRate       = 0.0F;
            Float32 CloudWindOffset = 0.0F; /**< Integrated metres for the wind-scrolled slab. */
            UInt64 Generation       = 0ULL; /**< Assigned from the provider-wide monotonic counter. */
            UInt64 WorldId          = 0ULL; /**< World identity frozen at creation (0 once closed). */
            TSharedPtr<Internal::FWorldLease> WorldLease;
            TSharedPtr<Internal::FEnvironmentLeaseState> LeaseState;
        };

        [[nodiscard]] TRuntimeResult<FEnvironmentHandle> OnCreate ( const FBusRequestContext &,
                                                                    const FEnvironmentDesc &InDesc ) noexcept;
        void OnDrive ( const FEnvironmentDriveRequest &InRequest ) noexcept;
        void OnReset ( const FEnvironmentResetRequest &InRequest ) noexcept;
        void OnFrameUpdate ( const FBusFrameTick &InTick ) noexcept;
        [[nodiscard]] Bool HasLiveWorld ( const FEnvironmentInstance &InInstance ) const noexcept;
        [[nodiscard]] FRenderEnvironment AssembleRenderEnvironment ( const FEnvironmentInstance &InInstance ) const noexcept;
        void PublishState ( const FEnvironmentInstance &InInstance ) noexcept;
        void DrainReleasedInstances () noexcept;

    private:

        TMap<FEnvironmentId, FEnvironmentInstance> Instances;
        UInt64 NextEnvironmentId = 1ULL;
        UInt64 NextGeneration    = 1ULL;
    };

} // namespace Runtime

} // namespace Lumen
