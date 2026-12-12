/**
 * @file RayTests.cpp
 * @brief Functional tests for Maths::FRay3f, FAabb3f, TTriangle, IntersectsRay and IntersectRayTriangle.
 */

#include <Concepts/TriviallyCopyable.hpp>

#include <Maths/Ray.hpp>
#include <Maths/Scalar.hpp>
#include <Maths/Triangle.hpp>
#include <Tests/UnitTest.hpp>

#include <cmath>
#include <limits>

namespace Lumen
{

namespace
{

    /** Triangle layout: three packed 3-vectors per instantiation, trivially copyable like TVec. */
    static_assert( sizeof( Maths::FTriangle3f ) == 3ULL * sizeof( Maths::FVec3f ) );
    static_assert( sizeof( Maths::FTriangle3d ) == 3ULL * sizeof( Maths::FVec3d ) );
    static_assert( sizeof( Maths::FTriangle3i ) == 3ULL * sizeof( Maths::FVec3i ) );
    static_assert( sizeof( Maths::FTriangle3u ) == 3ULL * sizeof( Maths::FVec3u ) );
    static_assert( Concepts::CTriviallyCopyable<Maths::FTriangle3f> );
    static_assert( Concepts::CIsSame<Maths::FTriangle3f::VertexType, Maths::FVec3f> );

    /** Unit box centered on the origin, shared by the slab tests. */
    [[nodiscard]] Maths::FAabb3f MakeUnitBox () noexcept
    {
        return Maths::FAabb3f{ .Min = Maths::FVec3f( -1.0F, -1.0F, -1.0F ), .Max = Maths::FVec3f( 1.0F, 1.0F, 1.0F ) };
    }

    /**
     *  FAabb3f
     */

    LUMEN_TEST( Aabb3f_Extend, GrowsToEnclosePoint )
    {
        Maths::FAabb3f Box{ .Min = Maths::FVec3f( 0.0F, 0.0F, 0.0F ), .Max = Maths::FVec3f( 1.0F, 1.0F, 1.0F ) };

        Box.Extend( Maths::FVec3f( -2.0F, 0.5F, 3.0F ) );

        LUMEN_CHECK_EQ( Box.Min.X, -2.0F );
        LUMEN_CHECK_EQ( Box.Min.Y, 0.0F );
        LUMEN_CHECK_EQ( Box.Max.Z, 3.0F );
        LUMEN_CHECK_EQ( Box.Max.X, 1.0F );
    }

    LUMEN_TEST( Aabb3f_CenterExtent, KnownBox )
    {
        const Maths::FAabb3f Box{ .Min = Maths::FVec3f( -1.0F, -2.0F, -3.0F ), .Max = Maths::FVec3f( 3.0F, 2.0F, 1.0F ) };

        const Maths::FVec3f Center = Box.Center();
        const Maths::FVec3f Extent = Box.Extent();

        LUMEN_CHECK_EQ( Center.X, 1.0F );
        LUMEN_CHECK_EQ( Center.Y, 0.0F );
        LUMEN_CHECK_EQ( Center.Z, -1.0F );
        LUMEN_CHECK_EQ( Extent.X, 4.0F );
        LUMEN_CHECK_EQ( Extent.Y, 4.0F );
        LUMEN_CHECK_EQ( Extent.Z, 4.0F );
    }

    /**
     *  IntersectsRay: slab test
     */

    LUMEN_TEST( IntersectsRay, StraightHit )
    {
        const Maths::FRay3f Ray{ .Origin = Maths::FVec3f( -5.0F, 0.0F, 0.0F ), .Direction = Maths::FVec3f( 1.0F, 0.0F, 0.0F ) };

        LUMEN_CHECK_TRUE( Maths::IntersectsRay( MakeUnitBox(), Ray, 100.0F ) );
    }

    LUMEN_TEST( IntersectsRay, MissesBesideBox )
    {
        const Maths::FRay3f Ray{ .Origin = Maths::FVec3f( -5.0F, 2.0F, 0.0F ), .Direction = Maths::FVec3f( 1.0F, 0.0F, 0.0F ) };

        LUMEN_CHECK_FALSE( Maths::IntersectsRay( MakeUnitBox(), Ray, 100.0F ) );
    }

    LUMEN_TEST( IntersectsRay, PointingAwayMisses )
    {
        const Maths::FRay3f Ray{ .Origin = Maths::FVec3f( -5.0F, 0.0F, 0.0F ), .Direction = Maths::FVec3f( -1.0F, 0.0F, 0.0F ) };

        LUMEN_CHECK_FALSE( Maths::IntersectsRay( MakeUnitBox(), Ray, 100.0F ) );
    }

    LUMEN_TEST( IntersectsRay, OriginInsideBoxHits )
    {
        const Maths::FRay3f Ray{ .Origin = Maths::FVec3f( 0.0F, 0.0F, 0.0F ), .Direction = Maths::FVec3f( 0.0F, 0.0F, -1.0F ) };

        LUMEN_CHECK_TRUE( Maths::IntersectsRay( MakeUnitBox(), Ray, 100.0F ) );
    }

    LUMEN_TEST( IntersectsRay, ZeroDirectionOutsideSlabMisses )
    {
        /** Direction has no z component and the origin sits outside the z slab: no 0 * Inf may leak in. */
        const Maths::FRay3f Ray{ .Origin = Maths::FVec3f( -5.0F, 0.0F, 5.0F ), .Direction = Maths::FVec3f( 1.0F, 0.0F, 0.0F ) };

        LUMEN_CHECK_FALSE( Maths::IntersectsRay( MakeUnitBox(), Ray, 100.0F ) );
    }

    LUMEN_TEST( IntersectsRay, MaxTClipsInterval )
    {
        const Maths::FRay3f Ray{ .Origin = Maths::FVec3f( -5.0F, 0.0F, 0.0F ), .Direction = Maths::FVec3f( 1.0F, 0.0F, 0.0F ) };
        const Maths::FAabb3f Box = MakeUnitBox();

        /** Box entry is at t = 4: a MaxT below that rejects, at exactly that accepts. */
        LUMEN_CHECK_FALSE( Maths::IntersectsRay( Box, Ray, 3.0F ) );
        LUMEN_CHECK_TRUE( Maths::IntersectsRay( Box, Ray, 4.0F ) );
    }

    /**
     *  IntersectRayTriangle: Moller-Trumbore
     */

    LUMEN_TEST( IntersectRayTriangle, CenterHit )
    {
        const Maths::FRay3f Ray{ .Origin = Maths::FVec3f( 0.25F, 0.25F, 5.0F ), .Direction = Maths::FVec3f( 0.0F, 0.0F, -1.0F ) };
        const Maths::FVec3f V0( 0.0F, 0.0F, 0.0F );
        const Maths::FVec3f V1( 1.0F, 0.0F, 0.0F );
        const Maths::FVec3f V2( 0.0F, 1.0F, 0.0F );

        const TOptional<Maths::FTriangleHit3f> Hit = Maths::IntersectRayTriangle( Ray, V0, V1, V2, 1.0E-12F );

        LUMEN_CHECK_TRUE( Hit.HasValue() );
        LUMEN_CHECK_TRUE( std::fabs( Hit->T - 5.0F ) < 1.0E-6F );
        LUMEN_CHECK_TRUE( std::fabs( Hit->U - 0.25F ) < 1.0E-6F );
        LUMEN_CHECK_TRUE( std::fabs( Hit->V - 0.25F ) < 1.0E-6F );
    }

    LUMEN_TEST( IntersectRayTriangle, MissesOutsideTriangle )
    {
        const Maths::FRay3f Ray{ .Origin = Maths::FVec3f( 2.0F, 2.0F, 5.0F ), .Direction = Maths::FVec3f( 0.0F, 0.0F, -1.0F ) };
        const Maths::FVec3f V0( 0.0F, 0.0F, 0.0F );
        const Maths::FVec3f V1( 1.0F, 0.0F, 0.0F );
        const Maths::FVec3f V2( 0.0F, 1.0F, 0.0F );

        LUMEN_CHECK_FALSE( Maths::IntersectRayTriangle( Ray, V0, V1, V2, 1.0E-12F ).HasValue() );
    }

    LUMEN_TEST( IntersectRayTriangle, BehindOriginMisses )
    {
        const Maths::FRay3f Ray{ .Origin    = Maths::FVec3f( 0.25F, 0.25F, -5.0F ),
                                 .Direction = Maths::FVec3f( 0.0F, 0.0F, -1.0F ) };
        const Maths::FVec3f V0( 0.0F, 0.0F, 0.0F );
        const Maths::FVec3f V1( 1.0F, 0.0F, 0.0F );
        const Maths::FVec3f V2( 0.0F, 1.0F, 0.0F );

        LUMEN_CHECK_FALSE( Maths::IntersectRayTriangle( Ray, V0, V1, V2, 1.0E-12F ).HasValue() );
    }

    LUMEN_TEST( IntersectRayTriangle, ParallelRayMisses )
    {
        const Maths::FRay3f Ray{ .Origin = Maths::FVec3f( 0.25F, 0.25F, 5.0F ), .Direction = Maths::FVec3f( 1.0F, 0.0F, 0.0F ) };
        const Maths::FVec3f V0( 0.0F, 0.0F, 0.0F );
        const Maths::FVec3f V1( 1.0F, 0.0F, 0.0F );
        const Maths::FVec3f V2( 0.0F, 1.0F, 0.0F );

        LUMEN_CHECK_FALSE( Maths::IntersectRayTriangle( Ray, V0, V1, V2, 1.0E-12F ).HasValue() );
    }

    LUMEN_TEST( IntersectRayTriangle, DegenerateTriangleMisses )
    {
        const Maths::FRay3f Ray{ .Origin = Maths::FVec3f( 0.25F, 0.25F, 5.0F ), .Direction = Maths::FVec3f( 0.0F, 0.0F, -1.0F ) };
        const Maths::FVec3f V0( 0.0F, 0.0F, 0.0F );
        const Maths::FVec3f Collinear( 1.0F, 0.0F, 0.0F );

        LUMEN_CHECK_FALSE( Maths::IntersectRayTriangle( Ray, V0, Collinear, Collinear, 1.0E-12F ).HasValue() );
    }

    /**
     *  FAabb3f::Empty and degenerate-input policy
     */

    LUMEN_TEST( FAabb3f_Empty, ExtendAccumulatesFarFromOrigin )
    {
        Maths::FAabb3f Box = Maths::FAabb3f::Empty();
        Box.Extend( Maths::FVec3f( 100.0F, 50.0F, -30.0F ) );
        Box.Extend( Maths::FVec3f( 120.0F, 40.0F, -10.0F ) );

        LUMEN_CHECK_TRUE( Maths::IsEqual( Box.Min.X, 100.0F ) );
        LUMEN_CHECK_TRUE( Maths::IsEqual( Box.Min.Y, 40.0F ) );
        LUMEN_CHECK_TRUE( Maths::IsEqual( Box.Min.Z, -30.0F ) );
        LUMEN_CHECK_TRUE( Maths::IsEqual( Box.Max.X, 120.0F ) );
        LUMEN_CHECK_TRUE( Maths::IsEqual( Box.Max.Y, 50.0F ) );
        LUMEN_CHECK_TRUE( Maths::IsEqual( Box.Max.Z, -10.0F ) );
    }

    LUMEN_TEST( IntersectsRay, EmptyBoxNeverHits )
    {
        const Maths::FRay3f Ray{ .Origin = Maths::FVec3f( -5.0F, 0.0F, 0.0F ), .Direction = Maths::FVec3f( 1.0F, 0.0F, 0.0F ) };

        LUMEN_CHECK_FALSE( Maths::IntersectsRay( Maths::FAabb3f::Empty(), Ray, 100.0F ) );
    }

    LUMEN_TEST( IntersectsRay, NaNDirectionNeverHits )
    {
        /** Origin inside the box: a permissive NaN path would report a phantom hit here. */
        const Float32 NaN = std::numeric_limits<Float32>::quiet_NaN();
        const Maths::FRay3f Ray{ .Origin = Maths::FVec3f( 0.0F, 0.0F, 0.0F ), .Direction = Maths::FVec3f( NaN, 0.0F, 0.0F ) };

        LUMEN_CHECK_FALSE( Maths::IntersectsRay( MakeUnitBox(), Ray, 100.0F ) );
    }

    LUMEN_TEST( IntersectRayTriangle, NaNInputNeverHits )
    {
        const Float32 NaN = std::numeric_limits<Float32>::quiet_NaN();
        const Maths::FRay3f NaNRay{ .Origin    = Maths::FVec3f( 0.25F, 0.25F, 5.0F ),
                                    .Direction = Maths::FVec3f( NaN, 0.0F, -1.0F ) };
        const Maths::FVec3f V0( 0.0F, 0.0F, 0.0F );
        const Maths::FVec3f V1( 1.0F, 0.0F, 0.0F );
        const Maths::FVec3f V2( 0.0F, 1.0F, 0.0F );

        LUMEN_CHECK_FALSE( Maths::IntersectRayTriangle( NaNRay, V0, V1, V2, 1.0E-12F ).HasValue() );
        LUMEN_CHECK_FALSE( Maths::IntersectRayTriangle( Maths::FRay3f{ .Origin    = Maths::FVec3f( NaN, 0.25F, 5.0F ),
                                                                       .Direction = Maths::FVec3f( 0.0F, 0.0F, -1.0F ) },
                                                        V0, V1, V2, 1.0E-12F )
                               .HasValue() );
    }

    LUMEN_TEST( IntersectsRay, NegativeMaxTNeverHits )
    {
        const Maths::FRay3f Ray{ .Origin = Maths::FVec3f( 0.0F, 0.0F, 0.0F ), .Direction = Maths::FVec3f( 0.0F, 0.0F, 0.0F ) };

        LUMEN_CHECK_FALSE( Maths::IntersectsRay( MakeUnitBox(), Ray, -1.0F ) );
        LUMEN_CHECK_TRUE( Maths::IntersectsRay( MakeUnitBox(), Ray, 0.0F ) );
    }

    LUMEN_TEST( IntersectsRay, OverflowingFarBoundStillHits )
    {
        /** FarT overflows to inf (tiny direction) but NearT = 1e38 <= InMaxT: the finite bound must count. */
        const Maths::FAabb3f Box{ .Min = Maths::FVec3f( 1.0E28F, -1.0F, -1.0F ), .Max = Maths::FVec3f( 3.0E38F, 1.0F, 1.0F ) };
        const Maths::FRay3f Ray{ .Origin    = Maths::FVec3f( 0.0F, 0.0F, 0.0F ),
                                 .Direction = Maths::FVec3f( 1.0E-10F, 0.0F, 0.0F ) };

        LUMEN_CHECK_TRUE( Maths::IntersectsRay( Box, Ray, 2.0E38F ) );
        LUMEN_CHECK_FALSE( Maths::IntersectsRay( Box, Ray, 1.0E37F ) );
    }

    LUMEN_TEST( FAabb3f_Center, HugeSameSignCorners )
    {
        const Maths::FAabb3f Box{ .Min = Maths::FVec3f( 3.0E38F, -1.0E38F, 0.0F ),
                                  .Max = Maths::FVec3f( 3.0E38F, -1.0E38F, 2.0F ) };
        const Maths::FVec3f C = Box.Center();

        LUMEN_CHECK_EQ( C.X, 3.0E38F );
        LUMEN_CHECK_EQ( C.Y, -1.0E38F );
        LUMEN_CHECK_EQ( C.Z, 1.0F );
    }

    /**
     *  Empty/default boxes, TransformAABB of empty, overflow corners, direct-division regressions
     */

    LUMEN_TEST( FAabb3f_Empty, ComponentsAreOppositeInfinities )
    {
        const Maths::FAabb3f Box = Maths::FAabb3f::Empty();

        LUMEN_CHECK_TRUE( std::isinf( Box.Min.X ) and std::signbit( Box.Min.X ) == false );
        LUMEN_CHECK_TRUE( std::isinf( Box.Min.Y ) and std::signbit( Box.Min.Y ) == false );
        LUMEN_CHECK_TRUE( std::isinf( Box.Min.Z ) and std::signbit( Box.Min.Z ) == false );
        LUMEN_CHECK_TRUE( std::isinf( Box.Max.X ) and std::signbit( Box.Max.X ) );
        LUMEN_CHECK_TRUE( std::isinf( Box.Max.Y ) and std::signbit( Box.Max.Y ) );
        LUMEN_CHECK_TRUE( std::isinf( Box.Max.Z ) and std::signbit( Box.Max.Z ) );

        /** Documented meaningless on Empty: Extent is -inf per axis, Center is NaN (inf + -inf halves). */
        const Maths::FVec3f Extent = Box.Extent();
        LUMEN_CHECK_TRUE( std::isinf( Extent.X ) and std::signbit( Extent.X ) );
        LUMEN_CHECK_TRUE( std::isinf( Extent.Y ) and std::isinf( Extent.Z ) );
        LUMEN_CHECK_TRUE( std::isnan( Box.Center().X ) );
    }

    LUMEN_TEST( FAabb3f_Default, IsOriginPointNotEmpty )
    {
        Maths::FAabb3f Box{};

        LUMEN_CHECK_TRUE( Box.Min == Maths::FVec3f( 0.0F ) );
        LUMEN_CHECK_TRUE( Box.Max == Maths::FVec3f( 0.0F ) );
        LUMEN_CHECK_TRUE( Box.Center() == Maths::FVec3f( 0.0F ) );
        LUMEN_CHECK_TRUE( Box.Extent() == Maths::FVec3f( 0.0F ) );

        /** Seeding Extend from the default box pulls the origin in; Empty() does not (tested above). */
        Box.Extend( Maths::FVec3f( 5.0F, 0.0F, 0.0F ) );
        LUMEN_CHECK_EQ( Box.Min.X, 0.0F );
        LUMEN_CHECK_EQ( Box.Max.X, 5.0F );
    }

    LUMEN_TEST( TransformAABB, EmptyInputStaysEmpty )
    {
        const auto Transform     = Maths::FMat4x4f::Translate( Maths::FVec3f( 10.0F, 20.0F, 30.0F ) ) *
                                   Maths::FMat4x4f::Scale( Maths::FVec3f( -2.0F, 3.0F, 4.0F ) );
        const Maths::FAabb3f Out = Maths::TransformAABB( Maths::FAabb3f::Empty(), Transform );

        LUMEN_CHECK_TRUE( std::isinf( Out.Min.X ) and not std::signbit( Out.Min.X ) );
        LUMEN_CHECK_TRUE( std::isinf( Out.Min.Y ) and not std::signbit( Out.Min.Y ) );
        LUMEN_CHECK_TRUE( std::isinf( Out.Min.Z ) and not std::signbit( Out.Min.Z ) );
        LUMEN_CHECK_TRUE( std::isinf( Out.Max.X ) and std::signbit( Out.Max.X ) );
        LUMEN_CHECK_TRUE( std::isinf( Out.Max.Y ) and std::signbit( Out.Max.Y ) );
        LUMEN_CHECK_TRUE( std::isinf( Out.Max.Z ) and std::signbit( Out.Max.Z ) );
    }

    LUMEN_TEST( TransformAABB, InvertedInputStaysEmpty )
    {
        const Maths::FAabb3f Inverted{ .Min = Maths::FVec3f( 1.0F, -1.0F, -1.0F ), .Max = Maths::FVec3f( -1.0F, 1.0F, 1.0F ) };
        const Maths::FAabb3f Out = Maths::TransformAABB( Inverted, Maths::FMat4x4f::Identity() );

        LUMEN_CHECK_TRUE( std::isinf( Out.Min.X ) and std::isinf( Out.Max.X ) );
    }

    LUMEN_TEST( FAabb3f_Center, OppositeSignOverflowCorners )
    {
        /** Regression: Min + (Max-Min)*0.5 computes Max-Min = +inf here and returns inf.
         *  Old result: (inf, 0, 0). Halved-corner sum returns the origin. */
        const Maths::FAabb3f Box{ .Min = Maths::FVec3f( -3.0E38F, -1.0F, -1.0F ), .Max = Maths::FVec3f( 3.0E38F, 1.0F, 1.0F ) };
        const Maths::FVec3f Center = Box.Center();

        LUMEN_CHECK_EQ( Center.X, 0.0F );
        LUMEN_CHECK_EQ( Center.Y, 0.0F );
        LUMEN_CHECK_EQ( Center.Z, 0.0F );
        LUMEN_CHECK_TRUE( Center.IsFinite() );
    }

    LUMEN_TEST( IntersectsRay, SubnormalDirectionDividesDirectly )
    {
        /** Regression: reciprocal multiply computes 1/1e-40 = inf, turning both slab bounds
         *  infinite and missing. Old result: false. Direct division gives near T = 1e5. */
        const Maths::FAabb3f Box{ .Min = Maths::FVec3f( 1.0E-35F, -1.0F, -1.0F ), .Max = Maths::FVec3f( 2.0E-35F, 1.0F, 1.0F ) };
        const Maths::FRay3f Ray{ .Origin    = Maths::FVec3f( 0.0F, 0.0F, 0.0F ),
                                 .Direction = Maths::FVec3f( 1.0E-40F, 0.0F, 0.0F ) };

        LUMEN_CHECK_TRUE( Maths::IntersectsRay( Box, Ray, 1.0E6F ) );
        /** Entry is at T = 1e5: a MaxT below that still rejects, pinning the true parameter. */
        LUMEN_CHECK_FALSE( Maths::IntersectsRay( Box, Ray, 9.0E4F ) );
    }

    LUMEN_TEST( IntersectsRay, HugeAndNonFiniteMaxT )
    {
        const Maths::FAabb3f Box{ .Min = Maths::FVec3f( 1.0E38F, -1.0F, -1.0F ), .Max = Maths::FVec3f( 2.0E38F, 1.0F, 1.0F ) };
        const Maths::FRay3f Ray{ .Origin = Maths::FVec3f( 0.0F, 0.0F, 0.0F ), .Direction = Maths::FVec3f( 1.0F, 0.0F, 0.0F ) };

        LUMEN_CHECK_TRUE( Maths::IntersectsRay( Box, Ray, std::numeric_limits<Float32>::max() ) );
        /** Documented policy: a non-finite InMaxT never hits, however the geometry lines up. */
        LUMEN_CHECK_FALSE( Maths::IntersectsRay( Box, Ray, std::numeric_limits<Float32>::infinity() ) );
        LUMEN_CHECK_FALSE( Maths::IntersectsRay( Box, Ray, std::numeric_limits<Float32>::quiet_NaN() ) );

        const Maths::FRay3f NaNOrigin{ .Origin    = Maths::FVec3f( std::numeric_limits<Float32>::quiet_NaN(), 0.0F, 0.0F ),
                                       .Direction = Maths::FVec3f( 1.0F, 0.0F, 0.0F ) };
        LUMEN_CHECK_FALSE( Maths::IntersectsRay( MakeUnitBox(), NaNOrigin, 100.0F ) );

        const Maths::FRay3f InfDirection{ .Origin    = Maths::FVec3f( 0.0F, 0.0F, 0.0F ),
                                          .Direction = Maths::FVec3f( std::numeric_limits<Float32>::infinity(), 0.0F, 0.0F ) };
        LUMEN_CHECK_FALSE( Maths::IntersectsRay( MakeUnitBox(), InfDirection, 100.0F ) );
    }

    LUMEN_TEST( IntersectsRay, BothBoundsOverflowedFallsBackToContainment )
    {
        /** Near/far on X both overflow to inf (tiny direction, huge slab): containment of the
         *  origin on that axis decides, without discarding the other axes. */
        const Maths::FAabb3f Box{ .Min = Maths::FVec3f( 1.0E30F, -1.0F, -1.0F ), .Max = Maths::FVec3f( 2.0E30F, 1.0F, 1.0F ) };
        const Maths::FRay3f Outside{ .Origin    = Maths::FVec3f( 0.0F, 0.0F, 0.0F ),
                                     .Direction = Maths::FVec3f( 1.0E-35F, 0.0F, 0.0F ) };
        const Maths::FRay3f Inside{ .Origin    = Maths::FVec3f( 1.5E30F, 0.0F, 0.0F ),
                                    .Direction = Maths::FVec3f( 1.0E-35F, 0.0F, 0.0F ) };

        LUMEN_CHECK_FALSE( Maths::IntersectsRay( Box, Outside, 10.0F ) );
        LUMEN_CHECK_TRUE( Maths::IntersectsRay( Box, Inside, 10.0F ) );
    }

    LUMEN_TEST( IntersectsRay, OriginOnSlabBoundaryCounts )
    {
        /** Origin exactly on the Min plane of a zero-direction axis is contained (inclusive slab). */
        const Maths::FRay3f OnPlane{ .Origin    = Maths::FVec3f( -5.0F, 0.0F, -1.0F ),
                                     .Direction = Maths::FVec3f( 1.0F, 0.0F, 0.0F ) };

        LUMEN_CHECK_TRUE( Maths::IntersectsRay( MakeUnitBox(), OnPlane, 100.0F ) );
    }

    /**
     *  IntersectRayTriangle: barycentric edges, epsilon gate, two-sidedness, subnormal-det regression
     */

    LUMEN_TEST( IntersectRayTriangle, EdgeAndVertexHitsAreAccepted )
    {
        const Maths::FVec3f V0( 0.0F, 0.0F, 0.0F );
        const Maths::FVec3f V1( 1.0F, 0.0F, 0.0F );
        const Maths::FVec3f V2( 0.0F, 1.0F, 0.0F );

        /** On the V0-V2 edge: U == 0, V == 0.5. */
        const TOptional<Maths::FTriangleHit3f> Edge02 = Maths::IntersectRayTriangle(
            Maths::FRay3f{ .Origin = Maths::FVec3f( 0.0F, 0.5F, 5.0F ), .Direction = Maths::FVec3f( 0.0F, 0.0F, -1.0F ) }, V0, V1,
            V2, 1.0E-12F );
        LUMEN_CHECK_TRUE( Edge02.HasValue() );
        LUMEN_CHECK_EQ( Edge02->U, 0.0F );
        LUMEN_CHECK_TRUE( std::fabs( Edge02->V - 0.5F ) < 1.0E-6F );

        /** On the V0-V1 edge: V == 0. */
        const TOptional<Maths::FTriangleHit3f> Edge01 = Maths::IntersectRayTriangle(
            Maths::FRay3f{ .Origin = Maths::FVec3f( 0.5F, 0.0F, 5.0F ), .Direction = Maths::FVec3f( 0.0F, 0.0F, -1.0F ) }, V0, V1,
            V2, 1.0E-12F );
        LUMEN_CHECK_TRUE( Edge01.HasValue() );
        LUMEN_CHECK_EQ( Edge01->V, 0.0F );

        /** On the hypotenuse: U + V == 1 exactly. */
        const TOptional<Maths::FTriangleHit3f> Hypotenuse = Maths::IntersectRayTriangle(
            Maths::FRay3f{ .Origin = Maths::FVec3f( 0.5F, 0.5F, 5.0F ), .Direction = Maths::FVec3f( 0.0F, 0.0F, -1.0F ) }, V0, V1,
            V2, 1.0E-12F );
        LUMEN_CHECK_TRUE( Hypotenuse.HasValue() );
        LUMEN_CHECK_TRUE( std::fabs( ( Hypotenuse->U + Hypotenuse->V ) - 1.0F ) < 1.0E-6F );
    }

    LUMEN_TEST( IntersectRayTriangle, JustOutsideHypotenuseMisses )
    {
        const Maths::FVec3f V0( 0.0F, 0.0F, 0.0F );
        const Maths::FVec3f V1( 1.0F, 0.0F, 0.0F );
        const Maths::FVec3f V2( 0.0F, 1.0F, 0.0F );
        const Maths::FRay3f Ray{ .Origin = Maths::FVec3f( 0.6F, 0.6F, 5.0F ), .Direction = Maths::FVec3f( 0.0F, 0.0F, -1.0F ) };

        LUMEN_CHECK_FALSE( Maths::IntersectRayTriangle( Ray, V0, V1, V2, 1.0E-12F ).HasValue() );
    }

    LUMEN_TEST( IntersectRayTriangle, OriginInTrianglePlaneMisses )
    {
        /** T == 0 is not strictly positive: a ray starting in the plane never reports a hit. */
        const Maths::FVec3f V0( 0.0F, 0.0F, 0.0F );
        const Maths::FVec3f V1( 1.0F, 0.0F, 0.0F );
        const Maths::FVec3f V2( 0.0F, 1.0F, 0.0F );
        const Maths::FRay3f Ray{ .Origin = Maths::FVec3f( 0.25F, 0.25F, 0.0F ), .Direction = Maths::FVec3f( 0.0F, 0.0F, -1.0F ) };

        LUMEN_CHECK_FALSE( Maths::IntersectRayTriangle( Ray, V0, V1, V2, 1.0E-12F ).HasValue() );
    }

    LUMEN_TEST( IntersectRayTriangle, BackFaceHitsAreTwoSided )
    {
        /** Moller-Trumbore here performs no winding culling: approaching from behind hits too. */
        const Maths::FVec3f V0( 0.0F, 0.0F, 0.0F );
        const Maths::FVec3f V1( 1.0F, 0.0F, 0.0F );
        const Maths::FVec3f V2( 0.0F, 1.0F, 0.0F );
        const Maths::FRay3f Ray{ .Origin = Maths::FVec3f( 0.25F, 0.25F, -5.0F ), .Direction = Maths::FVec3f( 0.0F, 0.0F, 1.0F ) };

        const TOptional<Maths::FTriangleHit3f> Hit = Maths::IntersectRayTriangle( Ray, V0, V1, V2, 1.0E-12F );
        LUMEN_CHECK_TRUE( Hit.HasValue() );
        LUMEN_CHECK_TRUE( std::fabs( Hit->T - 5.0F ) < 1.0E-6F );
    }

    LUMEN_TEST( IntersectRayTriangle, DeterminantEpsilonGateIsInclusive )
    {
        /** Unit right triangle looking down -Z has Det == 1 exactly (Edge1 . (Dir x Edge2)). */
        const Maths::FVec3f V0( 0.0F, 0.0F, 0.0F );
        const Maths::FVec3f V1( 1.0F, 0.0F, 0.0F );
        const Maths::FVec3f V2( 0.0F, 1.0F, 0.0F );
        const Maths::FRay3f Ray{ .Origin = Maths::FVec3f( 0.25F, 0.25F, 5.0F ), .Direction = Maths::FVec3f( 0.0F, 0.0F, -1.0F ) };

        LUMEN_CHECK_TRUE( Maths::IntersectRayTriangle( Ray, V0, V1, V2, 1.0F ).HasValue() );
        LUMEN_CHECK_FALSE( Maths::IntersectRayTriangle( Ray, V0, V1, V2, 2.0F ).HasValue() );
    }

    LUMEN_TEST( IntersectRayTriangle, SubnormalDeterminantNaNUBarycentricNeverHits )
    {
        /** Regression (Safety item 6): epsilon == 0 admits a subnormal Det (~1e-40 from 1e-20 edges),
         *  InvDet overflows to inf, and a zero Vec.Perp dot makes U = 0 * inf = NaN. The old
         *  (U < 0 || U > 1) checks both pass on NaN, V = inf and T = inf also pass, so the old code
         *  returned a hit {T=inf, U=NaN, V=inf}. The inverted checks reject NaN outright. */
        const Maths::FRay3f TinyRay{ .Origin    = Maths::FVec3f( 0.0F, 2.5E-21F, 5.0F ),
                                     .Direction = Maths::FVec3f( 0.0F, 0.0F, -1.0F ) };
        const Maths::FVec3f TinyV0( 0.0F, 0.0F, 0.0F );
        const Maths::FVec3f TinyV1( 1.0E-20F, 0.0F, 0.0F );
        const Maths::FVec3f TinyV2( 0.0F, 1.0E-20F, 0.0F );

        /** Pin the construction: Det is a positive subnormal (1e-40) whose reciprocal is infinite,
         *  and Vec.Perp is exactly zero (Origin.X == V0.X, Perp == (1e-20, 0, 0)). */
        const Float32 DetProbe = Float32{ 1.0E-20F } * Float32{ 1.0E-20F };
        LUMEN_CHECK_TRUE( DetProbe > 0.0F );
        LUMEN_CHECK_TRUE( DetProbe < std::numeric_limits<Float32>::min() );
        LUMEN_CHECK_TRUE( std::isinf( Float32{ 1.0F } / DetProbe ) );

        LUMEN_CHECK_FALSE( Maths::IntersectRayTriangle( TinyRay, TinyV0, TinyV1, TinyV2, 0.0F ).HasValue() );

        /** Positive control at 1e-10 scale: Det = 1e-20 (normal), InvDet = 1e20 (finite), U = 0
         *  is a genuine edge hit with V = 0.25, T = 5e-10. The miss above is saturation, not geometry. */
        const Maths::FRay3f SmallRay{ .Origin    = Maths::FVec3f( 0.0F, 2.5E-11F, 5.0E-10F ),
                                      .Direction = Maths::FVec3f( 0.0F, 0.0F, -1.0F ) };
        const Maths::FVec3f SmallV1( 1.0E-10F, 0.0F, 0.0F );
        const Maths::FVec3f SmallV2( 0.0F, 1.0E-10F, 0.0F );

        const TOptional<Maths::FTriangleHit3f> Control = Maths::IntersectRayTriangle( SmallRay, TinyV0, SmallV1, SmallV2, 0.0F );
        LUMEN_CHECK_TRUE( Control.HasValue() );
        LUMEN_CHECK_EQ( Control->U, 0.0F );
        LUMEN_CHECK_TRUE( std::fabs( Control->V - 0.25F ) < 1.0E-6F );
        LUMEN_CHECK_TRUE( std::fabs( Control->T - 5.0E-10F ) < 1.0E-15F );
    }

    LUMEN_TEST( FAabb3f_Extend, HugeCornersStayFinite )
    {
        Maths::FAabb3f Box = Maths::FAabb3f::Empty();
        Box.Extend( Maths::FVec3f( -3.0E38F, 3.0E38F, 0.0F ) );
        Box.Extend( Maths::FVec3f( 3.0E38F, -3.0E38F, 2.0F ) );

        LUMEN_CHECK_EQ( Box.Min.X, -3.0E38F );
        LUMEN_CHECK_EQ( Box.Max.X, 3.0E38F );
        LUMEN_CHECK_EQ( Box.Min.Y, -3.0E38F );
        LUMEN_CHECK_EQ( Box.Max.Y, 3.0E38F );
        LUMEN_CHECK_TRUE( Box.Center().IsFinite() );
        LUMEN_CHECK_TRUE( Box.Center() == Maths::FVec3f( 0.0F, 0.0F, 1.0F ) );
    }

    LUMEN_TEST( RayAndHitDefaults, AreZeroInitialised )
    {
        const Maths::FRay3f Ray{};
        LUMEN_CHECK_TRUE( Ray.Origin == Maths::FVec3f( 0.0F ) );
        LUMEN_CHECK_TRUE( Ray.Direction == Maths::FVec3f( 0.0F ) );

        const Maths::FTriangleHit3f Hit{};
        LUMEN_CHECK_EQ( Hit.T, 0.0F );
        LUMEN_CHECK_EQ( Hit.U, 0.0F );
        LUMEN_CHECK_EQ( Hit.V, 0.0F );
    }

    /**
     *  TTriangle: derived quantities
     */

    LUMEN_TEST( TTriangle, KnownRightTriangle )
    {
        const Maths::FTriangle3f Triangle{ .Vertices = { Maths::FVec3f( 0.0F, 0.0F, 0.0F ), Maths::FVec3f( 3.0F, 0.0F, 0.0F ),
                                                         Maths::FVec3f( 0.0F, 3.0F, 0.0F ) } };

        LUMEN_CHECK_TRUE( Maths::IsEqual( Triangle.Centroid().X, 1.0F, 1.0E-6F ) );
        LUMEN_CHECK_TRUE( Maths::IsEqual( Triangle.Centroid().Y, 1.0F, 1.0E-6F ) );
        LUMEN_CHECK_EQ( Triangle.Centroid().Z, 0.0F );
        LUMEN_CHECK_TRUE( Triangle.FaceNormal() == Maths::FVec3f( 0.0F, 0.0F, 9.0F ) );
        LUMEN_CHECK_EQ( Triangle.Area(), 4.5F );
        LUMEN_CHECK_FALSE( Triangle.IsDegenerate() );
        LUMEN_CHECK_TRUE( Triangle.IsFinite() );
    }

    /* */

    LUMEN_TEST( TTriangle, IsFiniteRejectsNonFiniteVertex )
    {
        const Maths::FTriangle3f Triangle{ .Vertices = { Maths::FVec3f( 0.0F ),
                                                         Maths::FVec3f( std::numeric_limits<Float32>::quiet_NaN(), 0.0F, 0.0F ),
                                                         Maths::FVec3f( 0.0F, 1.0F, 0.0F ) } };

        LUMEN_CHECK_FALSE( Triangle.IsFinite() );
    }

    /* */

    LUMEN_TEST( TTriangle, CollinearTriangleIsDegenerate )
    {
        const Maths::FTriangle3f Triangle{ .Vertices = { Maths::FVec3f( 0.0F, 0.0F, 0.0F ), Maths::FVec3f( 1.0F, 0.0F, 0.0F ),
                                                         Maths::FVec3f( 2.0F, 0.0F, 0.0F ) } };

        LUMEN_CHECK_TRUE( Triangle.IsDegenerate() );
        LUMEN_CHECK_TRUE( Triangle.FaceNormal() == Maths::FVec3f( 0.0F ) );
        LUMEN_CHECK_EQ( Triangle.Area(), 0.0F );
    }

    /* */

    LUMEN_TEST( TTriangle, IntegralInstantiations )
    {
        const Maths::FTriangle3i Signed{ .Vertices = { Maths::FVec3i( 0 ), Maths::FVec3i( 3, 0, 0 ), Maths::FVec3i( 0, 3, 0 ) } };
        LUMEN_CHECK_TRUE( Signed.Centroid() == Maths::FVec3i( 1, 1, 0 ) );
        LUMEN_CHECK_TRUE( Signed.FaceNormal() == Maths::FVec3i( 0, 0, 9 ) );
        LUMEN_CHECK_FALSE( Signed.IsDegenerate() );

        const Maths::FTriangle3u Unsigned{
            .Vertices = { Maths::FVec3u( 0U ), Maths::FVec3u( 3U, 0U, 0U ), Maths::FVec3u( 0U, 3U, 0U ) } };
        LUMEN_CHECK_TRUE( Unsigned.Centroid() == Maths::FVec3u( 1U, 1U, 0U ) );
        LUMEN_CHECK_TRUE( Unsigned.FaceNormal() == Maths::FVec3u( 0U, 0U, 9U ) );

        const Maths::FTriangle3d Double{
            .Vertices = { Maths::FVec3d( 0.0 ), Maths::FVec3d( 3.0, 0.0, 0.0 ), Maths::FVec3d( 0.0, 3.0, 0.0 ) } };
        LUMEN_CHECK_EQ( Double.Area(), 4.5 );
    }

    /* */

    LUMEN_TEST( TTriangle, IndexAccessAndEquality )
    {
        Maths::FTriangle3f Triangle{};
        Triangle[1] = Maths::FVec3f( 1.0F, 0.0F, 0.0F );

        const Maths::FTriangle3f Same{
            .Vertices = { Maths::FVec3f( 0.0F ), Maths::FVec3f( 1.0F, 0.0F, 0.0F ), Maths::FVec3f( 0.0F ) } };
        LUMEN_CHECK_TRUE( Triangle == Same );
        LUMEN_CHECK_FALSE( Triangle != Same );
        LUMEN_CHECK_TRUE( Triangle[1] == Maths::FVec3f( 1.0F, 0.0F, 0.0F ) );
    }

    /* */

    LUMEN_TEST( IntersectRayTriangle, TriangleOverloadMatchesThreeVertexForm )
    {
        const Maths::FTriangle3f Triangle{ .Vertices = { Maths::FVec3f( 0.0F, 0.0F, 0.0F ), Maths::FVec3f( 3.0F, 0.0F, 0.0F ),
                                                         Maths::FVec3f( 0.0F, 3.0F, 0.0F ) } };
        const Maths::FRay3f Ray{ .Origin = Maths::FVec3f( 0.5F, 0.5F, 5.0F ), .Direction = Maths::FVec3f( 0.0F, 0.0F, -1.0F ) };

        const TOptional<Maths::FTriangleHit3f> ViaTriangle = Maths::IntersectRayTriangle( Ray, Triangle, 1.0E-12F );
        const TOptional<Maths::FTriangleHit3f> ViaVertices =
            Maths::IntersectRayTriangle( Ray, Triangle.Vertices[0], Triangle.Vertices[1], Triangle.Vertices[2], 1.0E-12F );

        LUMEN_CHECK_TRUE( ViaTriangle.HasValue() );
        LUMEN_CHECK_TRUE( ViaVertices.HasValue() );
        if ( ViaTriangle and ViaVertices )
        {
            LUMEN_CHECK_EQ( ViaTriangle->T, ViaVertices->T );
            LUMEN_CHECK_EQ( ViaTriangle->U, ViaVertices->U );
            LUMEN_CHECK_EQ( ViaTriangle->V, ViaVertices->V );
        }
    }

} // namespace

} // namespace Lumen
