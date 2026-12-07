/**
 * @file LaunchGameBootstrap.hpp
 * @brief Bootstraps the game launch process.
 */

#pragma once

#include <LaunchExport.hpp>

#include <Engine/EngineRuntime.hpp>
#include <Services/MulticastDelegate.hpp>

namespace Lumen
{

namespace Launch
{

    /**
     * @typedef FLaunchGameBootstrap
     * @brief Composition callback invoked on the Runtime before Start.
     */
    using FLaunchGameBootstrap = TDelegateCallback<Runtime::FEngineRuntime &>;

    /**
     * @brief Registers the game composition hook.
     *        The last registration wins.
     *        An empty callback restores the engine-only composition.
     *
     * @param InBoostrap Callback appending game modules through the Runtime
     */
    LAUNCH_EXPORT void RegisterGameBootstrap ( FLaunchGameBootstrap &InBoostrap ) noexcept;

    /**
     * @return The registered game composition hook, empty when no game registered one.
     */
    [[nodiscard]] LAUNCH_EXPORT const FLaunchGameBootstrap &GetGameBootstrap () noexcept;
} // namespace Launch

} // namespace Lumen
