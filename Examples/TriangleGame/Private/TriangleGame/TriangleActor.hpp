/**
 * @file TriangleActor.hpp
 * @brief Gameplay actor: integrates spin and publishes its transform through the injected registry.
 */

#pragma once

#include <Actor/Actor.hpp>
#include <Actor/ActorMessage.hpp>
#include <Maths/Matrix.hpp>
#include <World/WorldSpatialRegistry.hpp>

namespace Lumen
{

namespace TriangleGame
{

    /**
     * @class ATriangleActor
     * @brief Owns the triangle orientation; deterministic, journal-replayable, bus-agnostic.
     * @details Same injection pattern as ACameraActor: the registry is the only render boundary.
     */
    class ATriangleActor final : public AActor
    {
    public:

        ATriangleActor ( ActorID InId, FSpatialRegistry &InRegistry ) noexcept;

        void Receive ( const FMessage &InMessage ) noexcept override;
        void OnTick ( Float64 InDeltaTime ) noexcept override;

        LUMEN_ACTOR_BODY( ATriangleActor )

    private:

        void PublishTransform () noexcept;

    private:

        static constexpr Float32 MaxPitch = 1.45F;

        FSpatialRegistry *Registry = nullptr;
        Float32 Yaw                = 0.0F;
        Float32 Pitch              = 0.0F;
        Float32 YawVelocity        = 0.0F;
        Float32 PitchVelocity      = 0.0F;
    };

} // namespace TriangleGame

} // namespace Lumen
