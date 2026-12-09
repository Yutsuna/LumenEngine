/**
 * @file TriangleMessages.hpp
 * @brief Triangle actor protocol: messages in, events out. Plain data, no behaviour.
 * @details A message is a command: the actor decides what to do with it. An event is a fact: the actor emits it
 *          after it decided. Ids derive from the stable names below, so journals stay replayable across builds
 *          and there is no id range to manage by hand.
 */

#pragma once

#include <Actor/ActorProtocol.hpp>
#include <Core/CoreTypes.hpp>
#include <Maths/Scalar.hpp>

namespace Lumen
{

namespace TriangleGame
{

    /**
     * @struct FSetSpin
     * @brief Command: spin request, normalised per axis (-1 .. +1). The actor scales it by its own speed.
     */
    struct FSetSpin final
    {
        LUMEN_ACTOR_MESSAGE( "TriangleGame.SetSpin", 1 )

        Float32 Yaw   = 0.0F;
        Float32 Pitch = 0.0F;

        /**
         * @brief Checked by the engine before dispatch: a failing message never reaches the actor.
         * @details NaN fails every comparison, so this also rejects non-finite values.
         */
        [[nodiscard]] constexpr Bool IsValid () const noexcept;
    };

    /**
     * @struct FResetPose
     * @brief Command: back to the initial orientation. The current spin command is left untouched.
     */
    struct FResetPose final
    {
        LUMEN_ACTOR_MESSAGE( "TriangleGame.ResetPose", 1 )
    };

    /**
     * @struct FSpinChanged
     * @brief Event: the angular velocity (radians per second) the actor is now applying.
     */
    struct FSpinChanged final
    {
        LUMEN_ACTOR_EVENT( "TriangleGame.SpinChanged" )

        Float32 YawVelocity   = 0.0F;
        Float32 PitchVelocity = 0.0F;
    };

    /**
     * @struct FTriangleSpinPayload
     * @brief Bus DTO of the game service surface (topics), in angular velocities.
     * @details NOTE: Interim adapter: the module converts this bus payload to and from the normalised actor
     *          command until the command topic and relay replace it (Phases 4 and 9).
     */
    struct FTriangleSpinPayload final
    {
        Float32 YawVelocity   = 0.0F;
        Float32 PitchVelocity = 0.0F;
    };

} // namespace TriangleGame

} // namespace Lumen

#include "Inline/TriangleMessages.inl"
