/**
 * @file PathTracingBvhSah.cpp
 * @brief Implements the binned SAH splitter: centroid binning, cost sweep and partitioning.
 */

#include <Renderer/PathTracing/Bvh/PathTracingBvhSah.hpp>

#include <Algo/Sort.hpp>

#include <utility>

/**
 * Public
 */

Lumen::UInt32 Lumen::PathTracing::FPTBvhSahSplitter::SplitMiddle () noexcept
{
    /**
     * INFO: No centroid extent to sweep when every centroid coincides: fall back to the median split.
     */

    if ( not ComputeCentroidFrame() ) [[unlikely]]
    {
        return MedianSplitMiddle();
    }

    BuildBins();
    BuildSuffixes();

    /**
     * INFO: Bins and suffix aggregates are ready: sweep for the cheapest boundary, then partition at it.
     */

    const Lumen::TOptional<Lumen::UInt32> BestBin = BestSplitBin();
    if ( not BestBin ) [[unlikely]]
    {
        return MedianSplitMiddle();
    }
    return Partition( *BestBin );
}

/**
 * Private
 */

Lumen::Bool Lumen::PathTracing::FPTBvhSahSplitter::ComputeCentroidFrame () noexcept
{
    /**
     * INFO: Accumulate the range centroids; binning and splitting happen along their largest extent.
     */

    Lumen::Maths::FAabb3f CentroidBounds = Lumen::Maths::FAabb3f::Empty();
    for ( Lumen::UInt32 Index = Begin; Index < End; ++Index )
    {
        CentroidBounds.Extend( Work[Order[Index]].Geometry.Centroid() );
    }

    /**
     * INFO: Only the chosen axis frame is kept; a zero length tells the caller to use the median fallback.
     */

    const Lumen::Maths::FVec3f Extent = CentroidBounds.Extent();
    SplitAxis                         = LargestExtentAxis( Extent );
    AxisOrigin                        = CentroidBounds.Min[SplitAxis];
    AxisLength                        = Extent[SplitAxis];
    return AxisLength > 0.0F;
}

/* */

void Lumen::PathTracing::FPTBvhSahSplitter::BuildBins () noexcept
{
    /**
     * INFO: Reset every bin first so a reused splitter never carries triangles from a previous range.
     */

    for ( Lumen::USize Bin = 0ULL; Bin < BinCount; ++Bin )
    {
        Bins[Bin] = Lumen::PathTracing::FPTBvhSahBin{};
    }

    /**
     * INFO: Bin each triangle by centroid and grow its bin bounds with the triangle vertices.
     */

    for ( Lumen::UInt32 Index = Begin; Index < End; ++Index )
    {
        const Lumen::UInt32 BinIndex = BinIndexOf( Order[Index] );
        ++Bins[BinIndex].Count;
        Work[Order[Index]].ExtendBounds( Bins[BinIndex].Bounds );
    }
}

/* */

void Lumen::PathTracing::FPTBvhSahSplitter::BuildSuffixes () noexcept
{
    /**
     * INFO: Suffix aggregates so each candidate split reads both sides in O(1).
     */

    for ( Lumen::USize Bin = 0ULL; Bin <= BinCount; ++Bin )
    {
        RightCounts[Bin] = 0U;
        RightBounds[Bin] = Lumen::Maths::FAabb3f::Empty();
    }

    /**
     * INFO: Walk right-to-left so each entry extends the already built suffix starting at the next bin.
     */

    for ( Lumen::ISize Bin = static_cast<Lumen::ISize>( BinCount ) - 1; Bin >= 0; --Bin )
    {
        const Lumen::USize Current = static_cast<Lumen::USize>( Bin );
        RightCounts[Current]       = RightCounts[Current + 1ULL] + Bins[Current].Count;
        RightBounds[Current]       = RightBounds[Current + 1ULL];
        if ( Bins[Current].Count > 0U )
        {
            RightBounds[Current].Extend( Bins[Current].Bounds.Min );
            RightBounds[Current].Extend( Bins[Current].Bounds.Max );
        }
    }
}

/* */

Lumen::TOptional<Lumen::UInt32> Lumen::PathTracing::FPTBvhSahSplitter::BestSplitBin () const noexcept
{
    Lumen::UInt32 BestBinValue       = BinCount - 1U;
    Lumen::Float32 BestCost          = 0.0F;
    Lumen::Bool bFoundSplit          = false;
    Lumen::UInt32 LeftCount          = 0U;
    Lumen::Maths::FAabb3f LeftBounds = Lumen::Maths::FAabb3f::Empty();

    /**
     * INFO: Grow the left side bin by bin and score each boundary with surface area times count.
     */

    for ( Lumen::USize Bin = 0ULL; Bin + 1ULL < BinCount; ++Bin )
    {
        LeftCount += Bins[Bin].Count;
        if ( Bins[Bin].Count > 0U )
        {
            LeftBounds.Extend( Bins[Bin].Bounds.Min );
            LeftBounds.Extend( Bins[Bin].Bounds.Max );
        }
        const Lumen::UInt32 RightCount = RightCounts[Bin + 1ULL];
        if ( LeftCount == 0U or RightCount == 0U )
        {
            continue;
        }
        const Lumen::Float32 Cost = ( BoundsSurfaceArea( LeftBounds ) * static_cast<Lumen::Float32>( LeftCount ) ) +
                                    ( BoundsSurfaceArea( RightBounds[Bin + 1ULL] ) * static_cast<Lumen::Float32>( RightCount ) );
        if ( not bFoundSplit or Cost < BestCost )
        {
            BestCost     = Cost;
            BestBinValue = static_cast<Lumen::UInt32>( Bin );
            bFoundSplit  = true;
        }
    }

    /**
     * INFO: No boundary had triangles on both sides: report no split and let the caller fall back.
     */

    if ( not bFoundSplit ) [[unlikely]]
    {
        return {};
    }
    return TOptional<UInt32>{ BestBinValue };
}

/* */

Lumen::UInt32 Lumen::PathTracing::FPTBvhSahSplitter::Partition ( const Lumen::UInt32 InSplitBin ) const noexcept
{
    Lumen::UInt32 Left  = Begin;
    Lumen::UInt32 Right = End;

    /**
     * INFO: Two-pointer partition: triangles at or before the split bin stay left, the rest move right.
     */

    while ( Left < Right )
    {
        if ( BinIndexOf( Order[Left] ) <= InSplitBin )
        {
            ++Left;
        }
        else
        {
            --Right;
            std::swap( Order[Left], Order[Right] );
        }
    }
    return Left;
}

/* */

Lumen::UInt32 Lumen::PathTracing::FPTBvhSahSplitter::MedianSplitMiddle () const noexcept
{
    const Lumen::USize BeginIndex = static_cast<Lumen::USize>( Begin );
    const Lumen::USize Count      = static_cast<Lumen::USize>( End - Begin );

    /**
     * INFO: Sorting by centroid along the split axis makes the range middle its spatial median.
     */

    Lumen::Algo::Sort( Lumen::TSpan<Lumen::UInt32>{ Order.data() + BeginIndex, Count },
                       [this] ( const Lumen::UInt32 InLeft, const Lumen::UInt32 InRight ) noexcept -> Lumen::Bool
    {
        return Work[InLeft].Geometry.Centroid()[SplitAxis] < Work[InRight].Geometry.Centroid()[SplitAxis];
    } );
    return Begin + static_cast<Lumen::UInt32>( Count / 2ULL );
}
