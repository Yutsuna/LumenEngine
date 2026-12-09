/**
 * @file TriangleActor.hpp
 * @brief Gameplay actor: owns the triangle orientation. Deterministic and journal-replayable.
 */

#pragma once

#include <World/SpatialActor.hpp>

#include <TriangleGame/TriangleMessages.hpp>

namespace Lumen
{

namespace TriangleGame
{

    /**
     * @class ATriangleActor
     * @brief Integrates the spin and publishes its pose. Knows neither the bus, nor the input, nor the renderer.
     * @details The engine generates Receive() from Messages and validates payloads before Handle(). The spatial
     *          registry arrives through the world-built context; this actor never sees it.
     */
    class ATriangleActor final : public TSpatialActor<ATriangleActor>
    {
    public:

        using Messages = TMessageList<FSetSpin, FResetPose>;
        using Events   = TEventList<FSpinChanged>;

        using TSpatialActor::OnFixedTick;
        using TSpatialActor::OnTick;
        using TSpatialActor::TSpatialActor;

        void OnSpawn () noexcept;
        void OnTick ( Float32 InDelta ) noexcept;

        void Handle ( const FSetSpin &InCommand ) noexcept;
        void Handle ( const FResetPose &InCommand ) noexcept;

    private:

        void PublishPose () noexcept;

    private:

        static constexpr Float32 SpinSpeed = 1.6F;  /**< rad/s at full input. */
        static constexpr Float32 MaxPitch  = 1.45F; /**< rad, just under 90 degrees. */

        Float32 Yaw           = 0.0F;
        Float32 Pitch         = 0.0F;
        Float32 YawVelocity   = 0.0F;
        Float32 PitchVelocity = 0.0F;
    };

} // namespace TriangleGame

} // namespace Lumen
