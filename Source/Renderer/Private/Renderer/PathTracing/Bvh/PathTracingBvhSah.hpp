/**
 * @file PathTracingBvhSah.hpp
 * @brief Binned surface-area-heuristic splitter for the path tracing BVH builder.
 */

#pragma once

#include <Core/CoreTypes.hpp>

#include <Maths/Ray.hpp>
#include <Maths/Vec.hpp>
#include <Memory/Span.hpp>
#include <Templates/Array.hpp>
#include <Templates/Optional.hpp>

#include <Renderer/PathTracing/Bvh/PathTracingBvhTriangle.hpp>

namespace Lumen
{

namespace PathTracing
{

    /**
     * @struct FPTBvhSahBin
     * @brief One centroid bin of the SAH sweep: its triangle count and their combined bounds.
     */
    struct FPTBvhSahBin final
    {
        UInt32 Count          = 0U;
        Maths::FAabb3f Bounds = Maths::FAabb3f::Empty();
    };

    /**
     * @class FPTBvhSahSplitter
     * @brief Partitions one BVH node range at the split minimizing the binned SAH cost.
     */
    class FPTBvhSahSplitter final
    {
    public:

        /** @brief Number of centroid bins swept by the split. */
        static constexpr UInt32 BinCount = 16U;

        FPTBvhSahSplitter ( TSpan<const FPTBvhTriangle> InWork, TSpan<UInt32> InOrder, UInt32 InBegin, UInt32 InEnd ) noexcept;

        /**
         * @brief Partitions the range and returns the middle index.
         * @return Index in [InBegin, InEnd] such that Order[InBegin, Index) goes left, [Index, InEnd) right.
         */
        [[nodiscard]] UInt32 SplitMiddle () noexcept;

        /** @brief Split axis chosen by the last SplitMiddle call (0 before the first call). */
        [[nodiscard]] USize Axis () const noexcept;

        /** @brief Bin InBin as filled by the last SplitMiddle call (all empty before the first call). */
        [[nodiscard]] const FPTBvhSahBin &BinAt ( USize InBin ) const noexcept;

    private:

        /** @brief Bin of triangle InTriangleIndex along the split axis; requires a non-degenerate axis. */
        [[nodiscard]] UInt32 BinIndexOf ( UInt32 InTriangleIndex ) const noexcept;

        /** @brief Computes the split axis and origin from the range centroids; false when every centroid coincides. */
        Bool ComputeCentroidFrame () noexcept;

        /** @brief Resets then fills the bins from the range triangles. */
        void BuildBins () noexcept;

        /** @brief Builds the suffix counts and bounds so each candidate split reads both sides in O(1). */
        void BuildSuffixes () noexcept;

        /** @brief Lowest-cost bin boundary with both sides non-empty, or empty when no boundary qualifies. */
        [[nodiscard]] TOptional<UInt32> BestSplitBin () const noexcept;

        /** @brief Partitions the range at InSplitBin and returns the middle index. */
        [[nodiscard]] UInt32 Partition ( UInt32 InSplitBin ) const noexcept;

        /**
         * @brief Median-split fallback: sorts the range by centroid on the split axis, returns the mid index.
         * @details Used only when every centroid coincides (SAH has no plane to sweep); halving the range
         *          still guarantees progress toward the depth cap.
         */
        [[nodiscard]] UInt32 MedianSplitMiddle () const noexcept;

        [[nodiscard]] static USize LargestExtentAxis ( const Maths::FVec3f &InExtent ) noexcept;

        /** @brief Surface area of a non-empty bounds box; empty accumulated boxes never reach here (count-guarded). */
        [[nodiscard]] static Float32 BoundsSurfaceArea ( const Maths::FAabb3f &InBounds ) noexcept;

        TSpan<const FPTBvhTriangle> Work;
        TSpan<UInt32> Order;
        UInt32 Begin       = 0U;
        UInt32 End         = 0U;
        USize SplitAxis    = 0ULL;
        Float32 AxisOrigin = 0.0F;
        Float32 AxisLength = 0.0F;
        TArray<FPTBvhSahBin, BinCount> Bins{};
        TArray<UInt32, BinCount + 1ULL> RightCounts{};
        TArray<Maths::FAabb3f, BinCount + 1ULL> RightBounds{};
    };

} // namespace PathTracing

} // namespace Lumen

#include "Inline/PathTracingBvhSah.inl"
