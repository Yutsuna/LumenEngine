/**
 * @file PathTracingBvhTreeBuilder.hpp
 * @brief Builds the BVH node tree of the path tracing scene, depth-first over the work triangles.
 */

#pragma once

#include <Core/CoreTypes.hpp>

#include <Maths/Ray.hpp>
#include <Memory/Span.hpp>
#include <Templates/Expected.hpp>
#include <Templates/Vector.hpp>

#include <Renderer/PathTracing/Bvh/PathTracingBvh.hpp>
#include <Renderer/PathTracing/Bvh/PathTracingBvhTriangle.hpp>

namespace Lumen
{

namespace PathTracing
{

    /**
     * @struct FPTBvhNodeRange
     * @brief One in-flight BVH node: its scene node index and its slice of the order array.
     * @details [Begin, End) indexes the builder order permutation, Depth counts edges from the root.
     */
    struct FPTBvhNodeRange final
    {
        UInt32 NodeIndex = 0U;
        UInt32 Begin     = 0U;
        UInt32 End       = 0U;
        UInt32 Depth     = 0U;

        /** @brief Number of triangles in the range (End - Begin). */
        [[nodiscard]] UInt32 Count () const noexcept;
    };

    /**
     * @class FPTBvhTreeBuilder
     * @brief Emits the BVH nodes, packed triangles and source-to-output mapping into a scene.
     */
    class FPTBvhTreeBuilder final
    {
    public:

        FPTBvhTreeBuilder ( TSpan<const FPTBvhTriangle> InWork,
                            const FPTBuildOptions &InOptions,
                            FPTScene &InOutScene,
                            TVector<UInt32> &OutSourceToOutput ) noexcept;

        FPTBvhTreeBuilder ( const FPTBvhTreeBuilder & )           = delete;
        FPTBvhTreeBuilder &operator=( const FPTBvhTreeBuilder & ) = delete;

        /**
         * @brief Builds the whole tree into the borrowed scene and mapping.
         * @return Failure only when a range exceeds the depth bound of the build options.
         */
        [[nodiscard]] TExpected<void, FRendererError> Build () noexcept;

    private:

        /** @brief Packs the range triangles into the scene and records their output positions. */
        void EmitLeaf ( const FPTBvhNodeRange &InRange, FPTBvhNode &InOutNode ) noexcept;

        /** @brief Combined bounds of every triangle in the range, in order. */
        [[nodiscard]] Maths::FAabb3f RangeBounds ( const FPTBvhNodeRange &InRange ) const noexcept;

        /** @brief Node bounds padded proportionally so degenerate ranges keep a non-empty box. */
        [[nodiscard]] static FPTBvhNode MakeNodeBounds ( const Maths::FAabb3f &InBounds ) noexcept;

        TSpan<const FPTBvhTriangle> Work;
        const FPTBuildOptions &Options;
        FPTScene &Scene;
        TVector<UInt32> &SourceToOutput;
        TVector<UInt32> Order;
        TVector<FPTBvhNodeRange> Stack;
    };

} // namespace PathTracing

} // namespace Lumen

#include "Inline/PathTracingBvhTreeBuilder.inl"
