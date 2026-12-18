/**
 * @file OverlayFrame.hpp
 * @brief The 2D geometry of one overlay: vertices, indices and the scissored draws that consume them.
 */

#pragma once

#include <Core/CoreTypes.hpp>

#include <cstddef>

#include <Maths/Color.hpp>
#include <Maths/Vec.hpp>

#include <Renderer/Execution/RenderFeature.hpp>

#include <Templates/Vector.hpp>

namespace Lumen
{

namespace UI
{

    /**
     * @struct FOverlayVertex
     * @brief One overlay vertex: pixel position (origin top-left, y down), atlas UV and premultiplied RGBA.
     * @details The layout is the vertex format of the overlay pipeline (the `Lumen/Overlay` program).
     */
    struct FOverlayVertex final
    {
        Maths::FVec2f Position;
        Maths::FVec2f UV;
        Maths::FColor Color;
    };

    static_assert( sizeof( FOverlayVertex ) == 32U, "The overlay pipeline reads a 32 byte vertex" );
    static_assert( offsetof( FOverlayVertex, UV ) == 8U, "The UV attribute starts after the position" );
    static_assert( offsetof( FOverlayVertex, Color ) == 16U, "The color attribute starts after the UV" );

    /**
     * @struct FOverlayDraw
     * @brief A run of indices drawn under one scissor rectangle.
     */
    struct FOverlayDraw final
    {
        UInt32 FirstIndex = 0U;
        UInt32 IndexCount = 0U;

        /**
         * INFO: Ignored while bScissored is false: the draw then covers the whole target.
         */
        FRenderRect2D Scissor{};
        Bool bScissored = false;
    };

    /**
     * @struct FRenderOverlayFrame
     * @brief Everything the overlay feature draws for one frame, in submission order.
     * @details Defined here, not in Renderer: the renderer knows nothing about the overlay. Indices address Vertices
     *          (UInt32); draws partition Indices in order.
     */
    struct FRenderOverlayFrame final
    {
        TVector<FOverlayVertex> Vertices;
        TVector<UInt32> Indices;
        TVector<FOverlayDraw> Draws;

        /** @brief Empties the frame and keeps its capacity, so a frame rebuilt every tick stops allocating. */
        void Clear () noexcept;

        [[nodiscard]] Bool IsEmpty () const noexcept;
    };

} // namespace UI

} // namespace Lumen
