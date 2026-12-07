/**
 * @file RenderGraphTopologicalSorter.hpp
 * @brief Kahn topological ordering stage with deterministic ordinal tie-breaking.
 */

#pragma once

#include <Renderer/Graph/RenderGraphTypes.hpp>

namespace Lumen
{

class FRenderGraph;

/**
 * @class FTopologicalSorter
 * @brief Emits passes in dependency order, smallest ready ordinal first.
 * @details Runs over every pass or only over the active (non-culled) subset, and reports the
 *          first pass still blocked when the remaining graph contains a cycle.
 */
class FTopologicalSorter final
{
public:

    explicit FTopologicalSorter ( FRenderGraph &InGraph ) noexcept;

    [[nodiscard]] FRenderExpected Run ( Bool bActiveOnly ) noexcept;

private:

    [[nodiscard]] Bool IsCounted ( const FRenderPass &InPass, Bool bActiveOnly ) const noexcept;
    USize SeedReadyPasses ( Bool bActiveOnly ) noexcept;
    void EmitReadyPasses ( Bool bActiveOnly, TVector<UInt32> &InOutOutput ) noexcept;
    void ReleaseDependent ( UInt32 InDependent, Bool bActiveOnly ) noexcept;
    [[nodiscard]] FRenderExpected FindCycleError ( Bool bActiveOnly ) const noexcept;
    void AssignTopologicalPositions ( const TVector<UInt32> &InOutput ) const noexcept;

    FRenderGraph &Graph;
};

} // namespace Lumen
