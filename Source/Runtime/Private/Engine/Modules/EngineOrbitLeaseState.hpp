/**
 * @file EngineOrbitLeaseState.hpp
 * @brief Private shared lease state of runtime orbit instances.
 */

#pragma once

#include <Core/CoreTypes.hpp>

#include <Services/OrbitService.hpp>

namespace Lumen
{

namespace Runtime
{

    namespace Internal
    {

        /**
         * @struct FOrbitLeaseState
         * @brief Shared state behind every FOrbitHandle lease of one orbit instance.
         * @details The last public release marks the instance released (flag only); the orbit
         *          provider destroys its camera and instance on its next drain point. The state
         *          never points back at the provider, so handles outliving it stay valid memory.
         */
        struct FOrbitLeaseState final
        {
            void RetainPublicLease () noexcept;
            /** @return True when this was the last public lease (the instance is now released). */
            [[nodiscard]] Bool ReleasePublicLease () noexcept;
            [[nodiscard]] Bool IsReleased () const noexcept;

            FOrbitId Id;

        private:

            TAtomic<UInt32> PublicLeases{ 0U };
            TAtomic<Bool> bReleased{ false };
        };

    } // namespace Internal

} // namespace Runtime

} // namespace Lumen
