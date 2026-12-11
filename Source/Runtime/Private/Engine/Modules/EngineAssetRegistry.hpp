/**
 * @file EngineAssetRegistry.hpp
 * @brief CPU-side, session-independent registry of engine-allocated renderer assets.
 */

#pragma once

#include <Engine/Modules/EngineAssetLeaseState.hpp>
#include <Services/RendererService.hpp>

#include <Memory/SharedPtr.hpp>
#include <Templates/Vector.hpp>

namespace Lumen
{

namespace Runtime
{

    /**
     * @class FEngineAssetRegistry
     * @brief Monotonic engine identifiers and copied CPU payloads behind the asset leases.
     * @details Game-thread only, owned by the renderer provider. Storage is two dense slot
     *          vectors indexed by allocation order (slot = id - base), which keeps replay at
     *          session open in ascending identifier order; drained front slots compact away.
     *          The CPU registry itself is unbounded in count by design at this stage: the
     *          binding capacity is the render session's per-kind asset capacity, enforced at
     *          replay/upload with the asset identifier in the diagnostic.
     */
    class FEngineAssetRegistry final
    {
    public:

        /**
         * @struct FDrainedAssetIds
         * @brief Identifiers retired since the previous drain, in ascending order per kind.
         */
        struct FDrainedAssetIds final
        {
            TVector<FRenderGeometryId> Geometries;
            TVector<FRenderMaterialId> Materials;
        };

    public:

        /** @brief Validates, copies and leases one geometry under the next engine identifier. */
        [[nodiscard]] FCreateGeometryResult CreateGeometry ( const FGeometryDesc &InDesc ) noexcept;

        /** @brief Leases one already-resolved material under the next engine identifier. */
        [[nodiscard]] FCreateMaterialResult CreateMaterial ( FString InQualifiedShaderName,
                                                             TSharedPtr<const FRenderShaderSet> InShaders,
                                                             ERenderCullMode InCull,
                                                             TOptional<FSurfaceDesc> InSurface ) noexcept;

        /** @brief Erases retired entries and returns their identifiers for ordered renderer releases. */
        [[nodiscard]] FDrainedAssetIds DrainRetired () noexcept;

        /** @brief Returns the live (non-retired) geometry states in ascending identifier order. */
        [[nodiscard]] TVector<TSharedPtr<Internal::FGeometryLeaseState>> GetLiveGeometries () const noexcept;

        /** @brief Returns the live (non-retired) material states in ascending identifier order. */
        [[nodiscard]] TVector<TSharedPtr<Internal::FMaterialLeaseState>> GetLiveMaterials () const noexcept;

        /** @brief Drops every retained state (provider stop); outstanding handles stay valid memory. */
        void Clear () noexcept;

    private:

        void CompactGeometries () noexcept;
        void CompactMaterials () noexcept;

    private:

        TVector<TSharedPtr<Internal::FGeometryLeaseState>> Geometries;
        USize GeometryHead    = 0ULL;
        UInt64 GeometryBaseId = 1ULL;
        UInt64 NextGeometryId = 1ULL;
        TVector<TSharedPtr<Internal::FMaterialLeaseState>> Materials;
        USize MaterialHead    = 0ULL;
        UInt64 MaterialBaseId = 1ULL;
        UInt64 NextMaterialId = 1ULL;
    };

} // namespace Runtime

} // namespace Lumen
