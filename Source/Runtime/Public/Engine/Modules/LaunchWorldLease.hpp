/**
 * @file LaunchWorldLease.hpp
 * @brief Internal shared world storage used only by the world and renderer providers.
 */

#pragma once

#include <World/World.hpp>

namespace Lumen
{

namespace Launch
{

    class FLaunchWorldModule;

    namespace Internal
    {
        struct FWorldLease
        {
            explicit FWorldLease ( const FWorldDesc &InDesc ) noexcept;

            TUniquePtr<FWorld> World;
            FWorldIngressJournal Journal;
            FLaunchWorldModule *Owner = nullptr;
            UInt64 LastCompletedFrame = 0ULL;
        };
    } // namespace Internal

} // namespace Launch

} // namespace Lumen
