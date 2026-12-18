/**
 * @file EnginePostFeatureLeaseState.hpp
 * @brief Private shared lease state of one registered post feature.
 */

#pragma once

#include <Core/CoreTypes.hpp>

#include <Memory/SharedPtr.hpp>
#include <Renderer/Execution/RenderFeature.hpp>
#include <String/String.hpp>

namespace Lumen
{

namespace Runtime
{

    namespace Internal
    {

        /**
         * @struct FPostFeatureLeaseState
         * @brief Keeps the feature alive behind every FRenderPostFeatureHandle lease of one registration.
         * @details Same retirement contract as the asset lease states: the last public release only sets a
         *          flag, the provider removes the feature on its drain point.
         */
        struct FPostFeatureLeaseState final
        {
            void RetainPublicLease () noexcept;
            /** @return True when this was the last public lease (the registration is now retired). */
            [[nodiscard]] Bool ReleasePublicLease () noexcept;
            [[nodiscard]] Bool IsRetired () const noexcept;

            FString Name;
            Int32 Order = 0;
            TSharedPtr<IRenderFeature> Feature;

        private:

            TAtomic<UInt32> PublicLeases{ 0U };
            TAtomic<Bool> bRetired{ false };
        };

    } // namespace Internal

} // namespace Runtime

} // namespace Lumen
