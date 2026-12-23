/**
 * @file PathTracingBvhPacker.hpp
 * @brief Converts a built BVH to the node layout the shaders traverse.
 */

#pragma once

#include <Core/CoreTypes.hpp>
#include <Memory/Span.hpp>

#include <Templates/Expected.hpp>
#include <Templates/Vector.hpp>

#include <Renderer/Execution/RenderFrameTypes.hpp>
#include <Renderer/PathTracing/PathTracingConstants.hpp>

namespace Lumen
{

namespace PathTracing
{

    /**
     * @brief Packs a BVH into inner nodes that hold the bounds of both their children.
     * @details One fetch then tells which child a ray visits first, and leaves need no node of their own. Inner nodes
     *          keep their order: the root stays first. A tree made of one leaf becomes one inner node whose second
     *          child holds no triangle.
     * @return The packed nodes (none for an empty tree), or CapacityExceeded when a leaf does not fit a reference.
     */
    [[nodiscard]] TExpected<TVector<FPTPackedBvhNode>, FRendererError> PackBvhNodes ( TSpan<const FPTBvhNode> InNodes ) noexcept;

} // namespace PathTracing

} // namespace Lumen
