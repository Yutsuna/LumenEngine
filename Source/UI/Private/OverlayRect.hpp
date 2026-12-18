/**
 * @file OverlayRect.hpp
 * @brief Shared rectangle clipping for the overlay builder and render feature.
 */

#pragma once

#include <Core/CoreTypes.hpp>

#include <UI/OverlayFrame.hpp>

namespace Lumen
{

namespace UI
{

    /**
     * @brief The intersection of InA and InB, or a zero-sized rectangle at the intersection origin when disjoint.
     * @details Edges are computed in 64-bit and clamped, so extreme-but-typable rectangles cannot overflow.
     */
    [[nodiscard]] constexpr FRenderRect2D IntersectRects ( const FRenderRect2D &InA, const FRenderRect2D &InB ) noexcept;

} // namespace UI

} // namespace Lumen

#include "Inline/OverlayRect.inl"
