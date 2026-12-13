/**
 * @file EngineEnvironmentLeaseState.hpp
 * @brief Private shared lease state of runtime environment instances.
 */

#pragma once

#include <Core/CoreTypes.hpp>

#include <Services/EnvironmentService.hpp>

namespace Lumen
{

namespace Runtime
{

    namespace Internal
    {

        /**
         * @struct FEnvironmentLeaseState
         * @brief Shared state behind every FEnvironmentHandle lease of one environment instance.
         * @details The last public release marks the instance released (flag only); the
         *          environment provider retires it on its next drain point. The state never
         *          points back at the provider, so handles outliving it stay valid memory.
         */
        struct FEnvironmentLeaseState final
        {
            void RetainPublicLease () noexcept;
            /** @return True when this was the last public lease (the instance is now released). */
            [[nodiscard]] Bool ReleasePublicLease () noexcept;
            [[nodiscard]] Bool IsReleased () const noexcept;

            FEnvironmentId Id;

        private:

            TAtomic<UInt32> PublicLeases{ 0U };
            TAtomic<Bool> bReleased{ false };
        };

    } // namespace Internal

} // namespace Runtime

} // namespace Lumen
