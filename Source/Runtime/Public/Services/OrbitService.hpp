/**
 * @file OrbitService.hpp
 * @brief Engine orbit camera service: initialization and reset requests over the bus.
 */

#pragma once

#include <Camera/OrbitController.hpp>
#include <Engine/EngineBus.hpp>
#include <Errors/RuntimeError.hpp>
#include <Services/WorldService.hpp>

namespace Lumen
{

/**
 * @struct FOrbitInitializeDesc
 * @brief Inputs for initializing the engine-owned orbit camera.
 * @details `World` is borrowed for the duration of the synchronous request only; on success the orbit
 *          provider retains a copy of the world's lease, while ownership of the handle stays with the
 *          caller. `Controller` is the game-authored orbit policy (initial state, projection planes);
 *          the aspect ratio is not part of it: the provider initializes from the latest
 *          `Window.Extent` (1:1 until the first extent arrives) and re-applies it on extent changes.
 */
struct FOrbitInitializeDesc final
{
    const FWorldHandle *World = nullptr;
    FOrbitControllerDesc Controller;
};

/**
 * @struct FOrbitResetRequest
 * @brief Empty command payload typing the `Orbit.Reset` request topic.
 */
struct FOrbitResetRequest final
{
    /* */
};

namespace Topics
{

    namespace Orbit
    {

        /**
         * @brief Initializes the provider-owned orbit camera in the caller's world.
         * @details Exactly one initialization attempt per run: a second request fails with
         *          `ERuntimeErrorCode::InvalidState` both after a successful initialization and after
         *          a failed attempt, instead of risking a duplicate active camera. A null or invalid
         *          world handle is rejected without consuming the attempt.
         */
        inline constexpr Runtime::TBusRequestTopic<FOrbitInitializeDesc, Runtime::TRuntimeResult<void>> Initialize{
            .Name = "Orbit.Initialize" };

        /** @brief Resets the orbit camera to the initial state supplied at initialization. */
        inline constexpr Runtime::TBusRequestTopic<FOrbitResetRequest, Runtime::TRuntimeResult<void>> Reset{ .Name =
                                                                                                                 "Orbit.Reset" };

    } // namespace Orbit

} // namespace Topics

} // namespace Lumen
