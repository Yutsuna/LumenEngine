/**
 * @file EngineAssetLeaseState.hpp
 * @brief Private shared lease state of runtime geometry and material assets.
 */

#pragma once

#include <Core/CoreTypes.hpp>

#include <Maths/Vec.hpp>
#include <Memory/SharedPtr.hpp>
#include <Renderer/Frame/RenderAssetTypes.hpp>
#include <Renderer/Frame/RenderFrameContracts.hpp>
#include <Rendering/RenderIds.hpp>
#include <String/String.hpp>
#include <Templates/Optional.hpp>
#include <Templates/Vector.hpp>

namespace Lumen
{

namespace Runtime
{

    namespace Internal
    {

        /**
         * @struct FGeometryLeaseState
         * @brief Owns the copied CPU geometry behind every FGeometryHandle lease of one asset.
         * @details The last public release retires the asset (flag only); the provider registry
         *          performs the costly erase and renderer release on its drain points. The state
         *          never points back at the provider, so handles outliving it stay valid memory.
         */
        struct FGeometryLeaseState final
        {
            void RetainPublicLease () noexcept;
            /** @return True when this was the last public lease (the asset is now retired). */
            [[nodiscard]] Bool ReleasePublicLease () noexcept;
            [[nodiscard]] Bool IsRetired () const noexcept;

            FRenderGeometryId Id;
            TVector<Maths::FVec3f> Positions;
            TVector<Maths::FVec3f> Colors;
            TVector<Maths::FVec3f> Normals;
            TVector<UInt32> Indices;

        private:

            TAtomic<UInt32> PublicLeases{ 0U };
            TAtomic<Bool> bRetired{ false };
        };

        /**
         * @struct FMaterialLeaseState
         * @brief Owns the resolved shader identity behind every FMaterialHandle lease of one asset.
         * @details Same retirement contract as FGeometryLeaseState.
         */
        struct FMaterialLeaseState final
        {
            void RetainPublicLease () noexcept;
            /** @return True when this was the last public lease (the asset is now retired). */
            [[nodiscard]] Bool ReleasePublicLease () noexcept;
            [[nodiscard]] Bool IsRetired () const noexcept;

            FRenderMaterialId Id;
            FString QualifiedShaderName;
            TSharedPtr<const FRenderShaderSet> Shaders;
            TOptional<FSurfaceDesc> Surface{};
            ERenderCullMode Cull = ERenderCullMode::Back;

        private:

            TAtomic<UInt32> PublicLeases{ 0U };
            TAtomic<Bool> bRetired{ false };
        };

    } // namespace Internal

} // namespace Runtime

} // namespace Lumen
