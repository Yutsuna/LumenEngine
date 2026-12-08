/**
 * @file TriangleMessages.hpp
 * @brief Game-local actor messages; gameplay state never crosses the bus.
 */

#pragma once

#include <Core/CoreTypes.hpp>

namespace Lumen
{

namespace TriangleGame
{

    /**
     * @enum ETriangleMessage
     * @brief Message types understood by ATriangleActor; 200+ stays clear of EEngineMessage.
     */
    namespace ETriangleMessage
    {

        enum Type : UInt8
        {
            SetSpin = 200, /**< Replaces the spin velocity. Payload: FTriangleSpinPayload */
            ResetSpin,     /**< Zeroes angles and velocity. No payload. */
        };

    } // namespace ETriangleMessage

    /**
     * @struct FTriangleSpinPayload
     * @brief Angular velocity in radians per second, integrated by the actor.
     */
    struct FTriangleSpinPayload final
    {
        Float32 YawVelocity   = 0.0F;
        Float32 PitchVelocity = 0.0F;
    };

} // namespace TriangleGame

} // namespace Lumen
