/**
 * @file RenderGraphQueueSegmentBuilder.cpp
 * @brief Implements queue segment grouping and timeline dependency indexing.
 */

#include <Renderer/Graph/RenderGraphQueueSegmentBuilder.hpp>

#include <Renderer/Graph/RenderGraph.hpp>
#include <Renderer/Graph/RenderGraphCompileError.hpp>

#include <Algo/ForEach.hpp>
#include <Algo/Sort.hpp>

namespace
{

/** @brief Orders dependencies by destination segment, then by source segment (CSR layout). */
inline Lumen::Bool CompareQueueDependencies ( const Lumen::FRenderQueueDependency &InLeft,
                                              const Lumen::FRenderQueueDependency &InRight ) noexcept
{
    if ( InLeft.DestinationSegmentIndex != InRight.DestinationSegmentIndex )
    {
        return InLeft.DestinationSegmentIndex < InRight.DestinationSegmentIndex;
    }
    return InLeft.SourceSegmentIndex < InRight.SourceSegmentIndex;
}

} // namespace

/**
 * Public
 */

Lumen::FQueueSegmentBuilder::FQueueSegmentBuilder ( FRenderGraph &InGraph ) noexcept : Graph( InGraph )
{
    /* */
}

/* */

Lumen::FRenderExpected Lumen::FQueueSegmentBuilder::Build () noexcept
{
    /**
     * INFO: Clear the segments and dependencies and reset the per-queue state.
     */

    Graph.QueueSegments.clear();
    Graph.QueueDependencies.clear();
    NextSignalValues = TArray<UInt64, 3U>{ 1ULL, 1ULL, 1ULL };
    LastSegments =
        TArray<UInt32, 3U>{ InvalidRenderQueueSegmentIndex, InvalidRenderQueueSegmentIndex, InvalidRenderQueueSegmentIndex };

    /**
     * INFO: Build the segments, add and deduplicate their dependencies, then build the dependency index.
     */

    LUMEN_TRY_EXPECT_ERROR( BuildSegments() );
    LUMEN_TRY_EXPECT_ERROR( AddSegmentDependencies() );
    LUMEN_TRY_EXPECT_ERROR( SortAndDeduplicateDependencies() );
    BuildDependencyIndex();
    return {};
}

/**
 * Private
 */

Lumen::FRenderExpected Lumen::FQueueSegmentBuilder::BuildSegments () noexcept
{
    /**
     * INFO: Group the passes in execution order into consecutive queue segments.
     */

    for ( USize Position = 0U; Position < Graph.ExecutionOrder.size(); ++Position )
    {
        const UInt32 Ordinal    = Graph.ExecutionOrder.at( Position );
        const FRenderPass &Pass = Graph.Passes.at( Ordinal );
        LUMEN_TRY_EXPECT_ERROR( ExtendOrOpenSegment( Pass, Position ) );
        /**
         * INFO: Record the current segment index for the pass.
         */

        Graph.PassSegmentIndices.at( Ordinal ) = static_cast<UInt32>( Graph.QueueSegments.size() - 1U );
    }
    return {};
}

/* */

Lumen::FRenderExpected Lumen::FQueueSegmentBuilder::ExtendOrOpenSegment ( const FRenderPass &InPass,
                                                                          const USize InPosition ) noexcept
{
    const USize QueueIndex = static_cast<USize>( InPass.Desc.Queue );

    /**
     * INFO: Extend the current segment when the pass continues on the same queue.
     */

    if ( not Graph.QueueSegments.empty() and Graph.QueueSegments.back().Queue == InPass.Desc.Queue )
    {
        Graph.QueueSegments.back().EndPass = static_cast<UInt32>( InPosition + 1U );
        return {};
    }

    /**
     * INFO: Check the segment capacity limits before opening a new segment.
     */

    if ( Graph.QueueSegments.size() >= Graph.Capacities.PassCount or
         Graph.QueueSegments.size() >= InvalidRenderQueueSegmentIndex )
    {
        return MakeCompileError( ERenderErrorCode::CapacityExceeded, InPass.Ordinal );
    }

    /**
     * INFO: Open a new segment for the pass with its queue's next signal value.
     */

    const UInt32 SegmentIndex = static_cast<UInt32>( Graph.QueueSegments.size() );
    Graph.QueueSegments.push_back( FRenderQueueSegment{
        .Queue       = InPass.Desc.Queue,
        .BeginPass   = static_cast<UInt32>( InPosition ),
        .EndPass     = static_cast<UInt32>( InPosition + 1U ),
        .SignalValue = NextSignalValues.at( QueueIndex ),
    } );
    ++NextSignalValues.at( QueueIndex );

    /**
     * INFO: Depend on the previous segment of the same queue, if any, and mark this segment as its latest.
     */

    if ( LastSegments.at( QueueIndex ) != InvalidRenderQueueSegmentIndex )
    {
        LUMEN_TRY_EXPECT_ERROR( AddQueueDependency( LastSegments.at( QueueIndex ), SegmentIndex ) );
    }
    LastSegments.at( QueueIndex ) = SegmentIndex;
    return {};
}

/* */

Lumen::FRenderExpected Lumen::FQueueSegmentBuilder::AddSegmentDependencies () noexcept
{
    /**
     * INFO: Translate the pass dependencies in execution order into segment dependencies.
     */

    for ( const UInt32 Ordinal : Graph.ExecutionOrder )
    {
        const UInt32 Destination = Graph.PassSegmentIndices.at( Ordinal );
        for ( const UInt32 Dependency : Graph.Passes.at( Ordinal ).Dependencies )
        {
            LUMEN_TRY_EXPECT_ERROR( AddQueueDependency( Graph.PassSegmentIndices.at( Dependency ), Destination ) );
        }
    }
    return {};
}

/* */

Lumen::FRenderExpected Lumen::FQueueSegmentBuilder::AddQueueDependency ( const UInt32 InSource,
                                                                         const UInt32 InDestination ) noexcept
{
    /**
     * INFO: Skip dependencies within the same segment.
     */

    if ( InSource == InDestination )
    {
        return {};
    }
    /**
     *  NOTE: Duplicates are collected as-is and removed once, after sorting, in SortAndDeduplicateDependencies;
     *       checking the capacity here would count duplicates that the deduplication is about to drop.
     */
    Graph.QueueDependencies.push_back( FRenderQueueDependency{
        .SourceSegmentIndex      = InSource,
        .DestinationSegmentIndex = InDestination,
        .WaitValue               = Graph.QueueSegments.at( InSource ).SignalValue,
    } );
    return {};
}

/* */

Lumen::FRenderExpected Lumen::FQueueSegmentBuilder::SortAndDeduplicateDependencies () noexcept
{
    /**
     * INFO: Sort dependencies by destination segment, then source segment.
     */

    Algo::Sort( Graph.QueueDependencies, CompareQueueDependencies );

    /**
     * INFO: Duplicates are adjacent after sorting; compact them in place, then enforce the hard capacity on the
     *       deduplicated count.
     */
    USize UniqueCount = 0U;
    for ( USize Index = 0U; Index < Graph.QueueDependencies.size(); ++Index )
    {
        const FRenderQueueDependency &Dependency = Graph.QueueDependencies.at( Index );
        if ( UniqueCount > 0U )
        {
            const FRenderQueueDependency &Kept = Graph.QueueDependencies.at( UniqueCount - 1U );
            if ( Dependency.DestinationSegmentIndex == Kept.DestinationSegmentIndex and
                 Dependency.SourceSegmentIndex == Kept.SourceSegmentIndex )
            {
                continue;
            }
        }
        Graph.QueueDependencies.at( UniqueCount ) = Dependency;
        ++UniqueCount;
    }
    Graph.QueueDependencies.resize( UniqueCount );
    if ( UniqueCount > Graph.Capacities.QueueDependencyCount )
    {
        const UInt32 Destination = Graph.QueueDependencies.empty() ? InvalidRenderQueueSegmentIndex
                                                                   : Graph.QueueDependencies.back().DestinationSegmentIndex;
        return MakeCompileError( ERenderErrorCode::CapacityExceeded, InvalidRenderPassOrdinal, InvalidRenderResourceIndex,
                                 Destination );
    }
    return {};
}

/* */

void Lumen::FQueueSegmentBuilder::BuildDependencyIndex () noexcept
{
    /**
     * INFO: Reset each segment's dependency range.
     */

    Algo::ForEach( Graph.QueueSegments, [] ( FRenderQueueSegment &InSegment ) noexcept
    {
        InSegment.FirstDependency = 0U;
        InSegment.DependencyCount = 0U;
    } );

    /**
     * INFO: Build each destination segment's dependency range from the sorted dependencies.
     */

    for ( USize Index = 0U; Index < Graph.QueueDependencies.size(); ++Index )
    {
        const FRenderQueueDependency &Dependency = Graph.QueueDependencies.at( Index );
        FRenderQueueSegment &Segment             = Graph.QueueSegments.at( Dependency.DestinationSegmentIndex );
        if ( Segment.DependencyCount == 0U )
        {
            Segment.FirstDependency = static_cast<UInt32>( Index );
        }
        ++Segment.DependencyCount;
    }
}
