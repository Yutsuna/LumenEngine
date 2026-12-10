/**
 * @file RenderSnapshotView.hpp
 * @brief Immutable, non-owning view of one complete rendering snapshot.
 */

#pragma once

#include <SceneExport.hpp>

#include <Memory/Span.hpp>
#include <Templates/Optional.hpp>

#include <Rendering/RenderRecords.hpp>
#include <Rendering/RenderSnapshotTypes.hpp>

namespace Lumen
{

/**
 * @struct FRenderSnapshotView
 * @brief Exposes const spans over one complete, canonically sorted snapshot.
 * @details The header is copied into the view. The spans expire on the reader's next successful SwapReadBuffers call
 *          and must never be retained by render-graph or RHI command recording beyond that point.
 */
struct SCENE_EXPORT FRenderSnapshotView final
{
    FRenderSnapshotHeader Header{};
    TSpan<const FRenderTransformRecord> Transforms{};
    TSpan<const FRenderMeshRecord> Meshes{};
    TSpan<const FRenderCameraRecord> Cameras{};
    TSpan<const FRenderLightRecord> Lights{};

    /**
     * @brief Returns the active camera with the lowest proxy ID, or nullptr when no camera is active.
     * @details The returned pointer borrows the Cameras span: valid only until the next reader swap.
     */
    [[nodiscard]] const FRenderCameraRecord *FindActiveCamera () const noexcept;

    /**
     * @brief Returns the first visible mesh with the given geometry ID in snapshot order, or nullptr when none matches.
     * @details Matching is by equality only, with no special case for the invalid geometry ID. The returned
     *          pointer borrows the Meshes span: valid only until the next reader swap.
     */
    [[nodiscard]] const FRenderMeshRecord *FindMesh ( FRenderGeometryId InGeometryId ) const noexcept;

    /** @brief Returns a copy of the transform at the given index, or an empty optional when the index is out of range. */
    [[nodiscard]] TOptional<FRenderTransformRecord> GetTransform ( USize InIndex ) const noexcept;

    /**
     * @brief Computes Projection * View * World for one mesh proxy of this snapshot.
     * @details Precondition: InMesh.TransformIndex is valid in this view and the transform at that index
     *          carries the mesh proxy ID. Snapshots published by the scene extractor guarantee both; on
     *          hand-built views, guard the bounds with GetTransform first and check the proxy ID on the copy.
     */
    [[nodiscard]] Maths::FMat4x4f ComputeMvp ( const FRenderCameraRecord &InCamera,
                                               const FRenderMeshRecord &InMesh ) const noexcept;
};

} // namespace Lumen

#include "Inline/RenderSnapshotView.inl"
