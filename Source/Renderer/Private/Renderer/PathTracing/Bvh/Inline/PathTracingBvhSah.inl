/**
 * @file PathTracingBvhSah.inl
 * @brief Inline implementation of the BVH SAH splitter accessors.
 */

#pragma once

#include <Renderer/PathTracing/Bvh/PathTracingBvhSah.hpp>

#include <Maths/Scalar.hpp>

/**
 * Public
 */

inline Lumen::PathTracing::FPTBvhSahSplitter::FPTBvhSahSplitter ( TSpan<const FPTBvhTriangle> InWork,
                                                                  TSpan<UInt32> InOrder,
                                                                  const UInt32 InBegin,
                                                                  const UInt32 InEnd ) noexcept
    : Work( InWork ), Order( InOrder ), Begin( InBegin ), End( InEnd )
{
    LUMEN_ASSERT( Begin <= End );
    LUMEN_ASSERT( End <= Order.size() );
}

/* */

inline Lumen::USize Lumen::PathTracing::FPTBvhSahSplitter::Axis () const noexcept
{
    return SplitAxis;
}

/* */

inline const Lumen::PathTracing::FPTBvhSahBin &Lumen::PathTracing::FPTBvhSahSplitter::BinAt ( const USize InBin ) const noexcept
{
    LUMEN_ASSERT( InBin < BinCount );

    [[assume( InBin < BinCount )]];
    return Bins[InBin];
}

/* */

inline Lumen::UInt32 Lumen::PathTracing::FPTBvhSahSplitter::BinIndexOf ( const UInt32 InTriangleIndex ) const noexcept
{
    LUMEN_ASSERT( AxisLength > 0.0F );

    const Float32 Normalized = ( Work[InTriangleIndex].Geometry.Centroid()[SplitAxis] - AxisOrigin ) / AxisLength;
    const UInt32 Bin         = static_cast<UInt32>( Normalized * static_cast<Float32>( BinCount ) );
    return Maths::Min( Bin, BinCount - 1U );
}

/* */

/**
 * Private
 */

inline Lumen::USize Lumen::PathTracing::FPTBvhSahSplitter::LargestExtentAxis ( const Maths::FVec3f &InExtent ) noexcept
{
    if ( InExtent.X >= InExtent.Y and InExtent.X >= InExtent.Z )
    {
        return 0ULL;
    }
    return InExtent.Y >= InExtent.Z ? 1ULL : 2ULL;
}

/* */

inline Lumen::Float32 Lumen::PathTracing::FPTBvhSahSplitter::BoundsSurfaceArea ( const Maths::FAabb3f &InBounds ) noexcept
{
    const Maths::FVec3f Extent = InBounds.Extent();

    return 2.0F * ( ( Extent.X * Extent.Y ) + ( Extent.Y * Extent.Z ) + ( Extent.Z * Extent.X ) );
}
