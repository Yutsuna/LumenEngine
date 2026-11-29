/**
 * @file LaunchEngineConfig.hpp
 * @brief Launch-time configuration, filled during PreInit and immutable afterwards.
 */

#pragma once

#include <Concepts/TriviallyCopyable.hpp>
#include <Core/CoreTypes.hpp>

#include <HAL/PlatformTime.hpp>
#include <String/String.hpp>

namespace Lumen
{

namespace Launch
{
    /**
     * @struct FLaunchEngineConfig
     * @brief Plain data, trivially copyable. Passed by const reference to every module factory.
     */
    struct FLaunchEngineConfig
    {
        /** @brief Fixed simulation step in seconds (`-fixedstep=`). */
        Float64 FixedStep = HAL::FPlatformTime::DefaultTickRate;

        /** @brief Upper bound on a single frame delta, protects against the "spiral of death" (`-maxframetime=`). */
        Float64 MaxFrameTime = HAL::FPlatformTime::MaxTickRate;

        /** @brief Frame-rate cap, 0 = uncapped (`-fps=`). */
        Float64 MaxFPS = 60.0;

        /** @brief Stop after N frames, 0 = run until an exit is requested (`-maxframes=`). Handy for CI and benchmarks. */
        UInt64 MaxFrames = 0;

        /** @brief No window / no presentation (`-headless`). */
        Bool bHeadless = false;

        /** @brief Print the reconciled module graph as DOT on the first frame (`-moduledump`). */
        Bool bModuleDump = false;
    };

    static_assert( ::Lumen::Concepts::CTriviallyCopyable<FLaunchEngineConfig>,
                   "Modules copy the config out of the factory call." );

} // namespace Launch

} // namespace Lumen
