/**
 * @file LaunchEngineProcessGuard.hpp
 * @brief Guard for the Launch Engine process.
 */

#pragma once

#include <Core/NonCopyable.hpp>

namespace Lumen
{

namespace Launch
{

    /**
     * @class FLaunchEngineProcessGuard
     * @brief RAII Owner Launch Services
     */
    class FLaunchEngineProcessGuard final : public FNonCopyable
    {
    public:

        FLaunchEngineProcessGuard () noexcept;
        ~FLaunchEngineProcessGuard () noexcept;
    };

} // namespace Launch

} // namespace Lumen
