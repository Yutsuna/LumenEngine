/**
 * @file RenderGraphQueueSegmentBuilder.hpp
 * @brief Queue-segment and timeline-dependency stage over the execution order.
 */

#pragma once

#include <Renderer/Graph/RenderGraphTypes.hpp>
#include <Templates/Array.hpp>

namespace Lumen
{

class FRenderGraph;

/**
 * @class FQueueSegmentBuilder
 * @brief Groups consecutive same-queue passes into segments and links them with timeline waits.
 * @details Segment signal values are per-queue monotonic counters; dependencies between segments
 *          are collected from pass edges, deduplicated after sorting, and indexed in CSR form.
 */
class FQueueSegmentBuilder final
{
public:

    explicit FQueueSegmentBuilder ( FRenderGraph &InGraph ) noexcept;

    [[nodiscard]] FRenderExpected Build () noexcept;

private:

    [[nodiscard]] FRenderExpected BuildSegments () noexcept;
    [[nodiscard]] FRenderExpected ExtendOrOpenSegment ( const FRenderPass &InPass, USize InPosition ) noexcept;
    [[nodiscard]] FRenderExpected AddSegmentDependencies () noexcept;
    [[nodiscard]] FRenderExpected AddQueueDependency ( UInt32 InSource, UInt32 InDestination ) noexcept;
    [[nodiscard]] FRenderExpected SortAndDeduplicateDependencies () noexcept;
    void BuildDependencyIndex () noexcept;

    FRenderGraph &Graph;
    TArray<UInt64, 3U> NextSignalValues{ 1ULL, 1ULL, 1ULL };
    TArray<UInt32, 3U> LastSegments{ InvalidRenderQueueSegmentIndex, InvalidRenderQueueSegmentIndex,
                                     InvalidRenderQueueSegmentIndex };
};

} // namespace Lumen
