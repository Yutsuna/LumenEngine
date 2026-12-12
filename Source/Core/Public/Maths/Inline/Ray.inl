/**
 * @file Ray.inl
 * @brief Inline implementation of the ray queries declared in Ray.hpp.
 */

#pragma once

#include <Maths/Matrix.hpp>
#include <Maths/Ray.hpp>
#include <Maths/Scalar.hpp>

#include <limits>
#include <utility>

/**
 * Public
 */

constexpr Lumen::Maths::FAabb3f Lumen::Maths::FAabb3f::Empty () noexcept
{
    const Float32 Inf = std::numeric_limits<Float32>::infinity();
    return FAabb3f{ .Min = FVec3f{ Inf, Inf, Inf }, .Max = FVec3f{ -Inf, -Inf, -Inf } };
}

/* */

constexpr void Lumen::Maths::FAabb3f::Extend ( const Lumen::Maths::FVec3f &InPoint ) noexcept
{
    Min = FVec3f{ ::Lumen::Maths::Min( Min.X, InPoint.X ), ::Lumen::Maths::Min( Min.Y, InPoint.Y ),
                  ::Lumen::Maths::Min( Min.Z, InPoint.Z ) };
    Max = FVec3f{ ::Lumen::Maths::Max( Max.X, InPoint.X ), ::Lumen::Maths::Max( Max.Y, InPoint.Y ),
                  ::Lumen::Maths::Max( Max.Z, InPoint.Z ) };
}

/* */

constexpr Lumen::Maths::FVec3f Lumen::Maths::FAabb3f::Center () const noexcept
{
    /** Halved corners summed: finite for same-sign AND opposite-sign finite corners (each form of
        (Min+Max)/2 or Min+(Max-Min)/2 overflows on one of the two). Empty() still yields NaN. */
    return Min * static_cast<Float32>( 0.5 ) + Max * static_cast<Float32>( 0.5 );
}

/* */

constexpr Lumen::Maths::FVec3f Lumen::Maths::FAabb3f::Extent () const noexcept
{
    return Max - Min;
}

/* */

constexpr Lumen::Bool Lumen::Maths::IntersectsRay ( const Lumen::Maths::FAabb3f &InBox,
                                                    const Lumen::Maths::FRay3f &InRay,
                                                    const Lumen::Float32 InMaxT ) noexcept
{
    if ( ( InBox.Min.X > InBox.Max.X ) or ( InBox.Min.Y > InBox.Max.Y ) or ( InBox.Min.Z > InBox.Max.Z ) )
    {
        return false;
    }
    if ( ( not InRay.Origin.IsFinite() ) or ( not InRay.Direction.IsFinite() ) or ( not IsFinite( InMaxT ) ) or
         ( InMaxT < 0.0F ) )
    {
        return false;
    }

    Float32 IntervalMin = 0.0F;
    Float32 IntervalMax = InMaxT;

    const auto ClipAxis = [&IntervalMin, &IntervalMax] ( const Float32 InOriginComponent, const Float32 InDirectionComponent,
                                                         const Float32 InBoxMin, const Float32 InBoxMax ) noexcept -> Bool
    {
        if ( InDirectionComponent == 0.0F )
        {
            return InOriginComponent >= InBoxMin and InOriginComponent <= InBoxMax;
        }

        /** Direct division, not reciprocal multiply: 1/subnormal overflows to inf and would turn finite
            true parameters into spurious infinite bounds. Zero direction was branched out above. */
        Float32 NearT = ( InBoxMin - InOriginComponent ) / InDirectionComponent;
        Float32 FarT  = ( InBoxMax - InOriginComponent ) / InDirectionComponent;
        if ( ( NearT != NearT ) or ( FarT != FarT ) )
        {
            /** NaN bounds only arise from non-finite box corners: containment decides (and misses). */
            return InOriginComponent >= InBoxMin and InOriginComponent <= InBoxMax;
        }
        if ( NearT > FarT )
        {
            std::swap( NearT, FarT );
        }
        if ( ( not IsFinite( NearT ) ) and ( not IsFinite( FarT ) ) )
        {
            /** Both bounds overflowed (tiny direction): the slab is either entirely beyond the segment or
                contains the origin, which containment decides without discarding the other axes. */
            return InOriginComponent >= InBoxMin and InOriginComponent <= InBoxMax;
        }

        /** Exactly one bound may be infinite (the other overflowed): clamp the interval with the finite one. */
        if ( IsFinite( NearT ) )
        {
            IntervalMin = Max( IntervalMin, NearT );
        }
        if ( IsFinite( FarT ) )
        {
            IntervalMax = Min( IntervalMax, FarT );
        }
        return IntervalMax >= IntervalMin;
    };

    return ClipAxis( InRay.Origin.X, InRay.Direction.X, InBox.Min.X, InBox.Max.X ) and
           ClipAxis( InRay.Origin.Y, InRay.Direction.Y, InBox.Min.Y, InBox.Max.Y ) and
           ClipAxis( InRay.Origin.Z, InRay.Direction.Z, InBox.Min.Z, InBox.Max.Z );
}

/* */

constexpr Lumen::TOptional<Lumen::Maths::FTriangleHit3f>
Lumen::Maths::IntersectRayTriangle ( const Lumen::Maths::FRay3f &InRay,
                                     const Lumen::Maths::FVec3f &InVertex0,
                                     const Lumen::Maths::FVec3f &InVertex1,
                                     const Lumen::Maths::FVec3f &InVertex2,
                                     const Lumen::Float32 InDeterminantEpsilon ) noexcept
{
    const FVec3f Edge1 = InVertex1 - InVertex0;
    const FVec3f Edge2 = InVertex2 - InVertex0;
    const FVec3f Perp  = InRay.Direction.Cross( Edge2 );
    const Float32 Det  = Edge1.Dot( Perp );
    if ( not( Abs( Det ) >= InDeterminantEpsilon ) )
    {
        return {};
    }

    const Float32 InvDet = 1.0F / Det;
    const FVec3f Vec     = InRay.Origin - InVertex0;
    const Float32 U      = Vec.Dot( Perp ) * InvDet;
    if ( not( ( U >= 0.0F ) and ( U <= 1.0F ) ) )
    {
        return {};
    }

    const FVec3f Quad = Vec.Cross( Edge1 );
    const Float32 V   = InRay.Direction.Dot( Quad ) * InvDet;
    if ( not( ( V >= 0.0F ) and ( ( U + V ) <= 1.0F ) ) )
    {
        return {};
    }

    const Float32 T = Edge2.Dot( Quad ) * InvDet;
    if ( not( T > 0.0F ) )
    {
        return {};
    }

    return TOptional<FTriangleHit3f>{ FTriangleHit3f{ .T = T, .U = U, .V = V } };
}

/* */

constexpr Lumen::TOptional<Lumen::Maths::FTriangleHit3f>
Lumen::Maths::IntersectRayTriangle ( const Lumen::Maths::FRay3f &InRay,
                                     const Lumen::Maths::FTriangle3f &InTriangle,
                                     const Lumen::Float32 InDeterminantEpsilon ) noexcept
{
    return IntersectRayTriangle( InRay, InTriangle.Vertices[0], InTriangle.Vertices[1], InTriangle.Vertices[2],
                                 InDeterminantEpsilon );
}

/* */

constexpr Lumen::Maths::FAabb3f Lumen::Maths::TransformAABB ( const Lumen::Maths::FAabb3f &InBox,
                                                              const Lumen::Maths::FMat4x4f &InTransform ) noexcept
{
    if ( ( InBox.Min.X > InBox.Max.X ) or ( InBox.Min.Y > InBox.Max.Y ) or ( InBox.Min.Z > InBox.Max.Z ) )
    {
        return FAabb3f::Empty();
    }

    FAabb3f Result = FAabb3f::Empty();
    for ( USize CornerIndex = 0; CornerIndex < 8; ++CornerIndex )
    {
        const FVec3f Corner{ ( CornerIndex & 1ULL ) != 0 ? InBox.Max.X : InBox.Min.X,
                             ( CornerIndex & 2ULL ) != 0 ? InBox.Max.Y : InBox.Min.Y,
                             ( CornerIndex & 4ULL ) != 0 ? InBox.Max.Z : InBox.Min.Z };
        Result.Extend( TransformPoint( InTransform, Corner ) );
    }
    return Result;
}
