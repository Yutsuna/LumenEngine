/**
 * @file VecTests.cpp
 * @brief Exhaustive functional tests for Maths::TVec and NormalizePlane.
 */

#include <Concepts/TriviallyCopyable.hpp>

#include <Maths/Vec.hpp>
#include <Tests/UnitTest.hpp>

#include <cmath>
#include <compare>
#include <limits>
#include <type_traits>
#include <utility>

namespace Lumen
{

namespace
{

    /**
     *  Compile-time invariants
     */

    /** Dimensions: 1..4 accepted, 0 and 5 rejected. */
    static_assert( Maths::Concepts::CVecDimension<Float32, 1> );
    static_assert( Maths::Concepts::CVecDimension<Float32, 2> );
    static_assert( Maths::Concepts::CVecDimension<Float32, 3> );
    static_assert( Maths::Concepts::CVecDimension<Float32, 4> );
    static_assert( !Maths::Concepts::CVecDimension<Float32, 0> );
    static_assert( !Maths::Concepts::CVecDimension<Float32, 5> );
    static_assert( !Maths::Concepts::CVecDimension<Maths::FVec3f, 3> );

    /** The standard aliases exist with the right underlying type. */
    static_assert( Concepts::CIsSame<Maths::FVec2f, Maths::TVec<Float32, 2>> );
    static_assert( Concepts::CIsSame<Maths::FVec3f, Maths::TVec<Float32, 3>> );
    static_assert( Concepts::CIsSame<Maths::FVec4f, Maths::TVec<Float32, 4>> );
    static_assert( Concepts::CIsSame<Maths::FVec2d, Maths::TVec<Float64, 2>> );
    static_assert( Concepts::CIsSame<Maths::FVec3d, Maths::TVec<Float64, 3>> );
    static_assert( Concepts::CIsSame<Maths::FVec4d, Maths::TVec<Float64, 4>> );
    static_assert( Concepts::CIsSame<Maths::FVec2i, Maths::TVec<Int32, 2>> );
    static_assert( Concepts::CIsSame<Maths::FVec3i, Maths::TVec<Int32, 3>> );
    static_assert( Concepts::CIsSame<Maths::FVec4i, Maths::TVec<Int32, 4>> );
    static_assert( Concepts::CIsSame<Maths::FVec2u, Maths::TVec<UInt32, 2>> );
    static_assert( Concepts::CIsSame<Maths::FVec3u, Maths::TVec<UInt32, 3>> );
    static_assert( Concepts::CIsSame<Maths::FVec4u, Maths::TVec<UInt32, 4>> );

    /** Cross-type constructor is explicit. */
    static_assert( !std::is_convertible_v<Maths::TVec<Float64, 3>, Maths::TVec<Float32, 3>> );
    static_assert( std::is_constructible_v<Maths::TVec<Float32, 3>, const Maths::TVec<Float64, 3> &> );

    /** Default-constructible and trivially copyable. */
    static_assert( std::is_default_constructible_v<Maths::FVec3f> );
    static_assert( Concepts::CTriviallyCopyable<Maths::FVec3f> );

    /** operator<=> yields the component's comparison category (strong for ints, partial for floats). */
    static_assert(
        Concepts::CIsSame<decltype( std::declval<Maths::FVec3i>() <=> std::declval<Maths::FVec3i>() ), std::strong_ordering> );
    static_assert(
        Concepts::CIsSame<decltype( std::declval<Maths::FVec3u>() <=> std::declval<Maths::FVec3u>() ), std::strong_ordering> );
    static_assert(
        Concepts::CIsSame<decltype( std::declval<Maths::FVec3f>() <=> std::declval<Maths::FVec3f>() ), std::partial_ordering> );
    static_assert(
        Concepts::CIsSame<decltype( std::declval<Maths::FVec4f>() <=> std::declval<Maths::FVec4f>() ), std::partial_ordering> );

    /**
     *  Construction
     */

    LUMEN_TEST( Vec_Ctor, DefaultIsZeroed )
    {
        const Maths::FVec2f V2;
        const Maths::FVec3f V3;
        const Maths::FVec4f V4;

        /** TVecData initialises `Data[Dimension] = {}` so default-constructed */
        /** vectors must be zeroed. */
        LUMEN_CHECK_TRUE( Maths::IsEqual( V2.X, 0.0F ) and Maths::IsEqual( V2.Y, 0.0F ) );
        LUMEN_CHECK_TRUE( Maths::IsEqual( V3.X, 0.0F ) and Maths::IsEqual( V3.Y, 0.0F ) and Maths::IsEqual( V3.Z, 0.0F ) );
        LUMEN_CHECK_TRUE( Maths::IsEqual( V4.X, 0.0F ) and Maths::IsEqual( V4.Y, 0.0F ) and Maths::IsEqual( V4.Z, 0.0F ) and
                          Maths::IsEqual( V4.W, 0.0F ) );
    }

    LUMEN_TEST( Vec_Ctor, ScalarBroadcast )
    {
        const Maths::FVec2f V2( 3.0F );
        const Maths::FVec3f V3( 7.0F );
        const Maths::FVec4f V4( -2.0F );

        LUMEN_CHECK_EQ( V2.X, 3.0F );
        LUMEN_CHECK_EQ( V2.Y, 3.0F );

        LUMEN_CHECK_EQ( V3.X, 7.0F );
        LUMEN_CHECK_EQ( V3.Y, 7.0F );
        LUMEN_CHECK_EQ( V3.Z, 7.0F );

        LUMEN_CHECK_EQ( V4.X, -2.0F );
        LUMEN_CHECK_EQ( V4.Y, -2.0F );
        LUMEN_CHECK_EQ( V4.Z, -2.0F );
        LUMEN_CHECK_EQ( V4.W, -2.0F );
    }

    LUMEN_TEST( Vec_Ctor, VariadicComponents )
    {
        const Maths::FVec2f V2( 1.0F, 2.0F );
        const Maths::FVec3f V3( 1.0F, 2.0F, 3.0F );
        const Maths::FVec4f V4( 1.0F, 2.0F, 3.0F, 4.0F );

        LUMEN_CHECK_EQ( V2.X, 1.0F );
        LUMEN_CHECK_EQ( V2.Y, 2.0F );

        LUMEN_CHECK_EQ( V3.X, 1.0F );
        LUMEN_CHECK_EQ( V3.Y, 2.0F );
        LUMEN_CHECK_EQ( V3.Z, 3.0F );

        LUMEN_CHECK_EQ( V4.X, 1.0F );
        LUMEN_CHECK_EQ( V4.Y, 2.0F );
        LUMEN_CHECK_EQ( V4.Z, 3.0F );
        LUMEN_CHECK_EQ( V4.W, 4.0F );
    }

    LUMEN_TEST( Vec_Ctor, VariadicAcceptsIntegersWhenConvertible )
    {
        /** ints are implicitly convertible to Float32 */
        const Maths::FVec3f V3( 1, 2, 3 );
        LUMEN_CHECK_EQ( V3.X, 1.0F );
        LUMEN_CHECK_EQ( V3.Y, 2.0F );
        LUMEN_CHECK_EQ( V3.Z, 3.0F );
    }

    LUMEN_TEST( Vec_Ctor, CrossTypeNarrowing )
    {
        const Maths::FVec3d Source( 1.5, 2.5, 3.5 );
        const Maths::FVec3f Narrowed( Source );

        LUMEN_CHECK_EQ( Narrowed.X, 1.5F );
        LUMEN_CHECK_EQ( Narrowed.Y, 2.5F );
        LUMEN_CHECK_EQ( Narrowed.Z, 3.5F );
    }

    LUMEN_TEST( Vec_Ctor, CrossTypeWidening )
    {
        const Maths::FVec3f Source( 0.25F, 0.5F, 0.75F );
        const Maths::FVec3d Widened( Source );

        LUMEN_CHECK_EQ( Widened.X, 0.25 );
        LUMEN_CHECK_EQ( Widened.Y, 0.5 );
        LUMEN_CHECK_EQ( Widened.Z, 0.75 );
    }

    LUMEN_TEST( Vec_Ctor, CrossTypeTruncatesFraction )
    {
        /** Int32 -> Float32 is fine; Float32 -> Int32 truncates toward zero. */
        const Maths::FVec3f Source( 1.9F, -1.9F, 0.0F );
        const Maths::FVec3i Truncated( Source );

        LUMEN_CHECK_EQ( Truncated.X, 1 );
        LUMEN_CHECK_EQ( Truncated.Y, -1 );
        LUMEN_CHECK_EQ( Truncated.Z, 0 );
    }

    LUMEN_TEST( Vec_Ctor, CopyAndAssignment )
    {
        const Maths::FVec3f A( 1.0F, 2.0F, 3.0F );
        Maths::FVec3f B( A );
        LUMEN_CHECK_TRUE( A == B );

        Maths::FVec3f C;
        C = A;
        LUMEN_CHECK_TRUE( A == C );

        Maths::FVec3f D;
        D = std::move( B );
        LUMEN_CHECK_TRUE( A == D );
    }

    /**
     *  Named components (X/Y/Z/W, R/G/B/A, S/T/P/Q, Width/Height) : same storage
     */

    LUMEN_TEST( Vec_Components, XAliasesRAndS )
    {
        Maths::FVec3f V( 1.0F, 2.0F, 3.0F );

        LUMEN_CHECK_EQ( V.R, 1.0F );
        LUMEN_CHECK_EQ( V.S, 1.0F );

        V.R = 10.0F;
        LUMEN_CHECK_EQ( V.X, 10.0F );
        LUMEN_CHECK_EQ( V.S, 10.0F );

        V.S = 20.0F;
        LUMEN_CHECK_EQ( V.X, 20.0F );
        LUMEN_CHECK_EQ( V.R, 20.0F );
    }

    LUMEN_TEST( Vec_Components, YAliasesGAndT )
    {
        Maths::FVec3f V( 1.0F, 2.0F, 3.0F );

        LUMEN_CHECK_EQ( V.G, 2.0F );
        LUMEN_CHECK_EQ( V.T, 2.0F );

        V.T = 99.0F;
        LUMEN_CHECK_EQ( V.Y, 99.0F );
    }

    LUMEN_TEST( Vec_Components, ZAliasesBAndP )
    {
        Maths::FVec3f V( 1.0F, 2.0F, 3.0F );

        LUMEN_CHECK_EQ( V.B, 3.0F );
        LUMEN_CHECK_EQ( V.P, 3.0F );

        V.B = -1.0F;
        LUMEN_CHECK_EQ( V.Z, -1.0F );
        LUMEN_CHECK_EQ( V.P, -1.0F );
    }

    LUMEN_TEST( Vec_Components, WAliasesAAndQ )
    {
        Maths::FVec4f V( 1.0F, 2.0F, 3.0F, 4.0F );

        LUMEN_CHECK_EQ( V.A, 4.0F );
        LUMEN_CHECK_EQ( V.Q, 4.0F );

        V.Q = 42.0F;
        LUMEN_CHECK_EQ( V.W, 42.0F );
        LUMEN_CHECK_EQ( V.A, 42.0F );
    }

    LUMEN_TEST( Vec_Components, Vec2WidthHeightAliasesXY )
    {
        Maths::FVec2f V( 4.0F, 8.0F );
        LUMEN_CHECK_EQ( V.Width, 4.0F );
        LUMEN_CHECK_EQ( V.Height, 8.0F );

        V.Width = 100.0F;
        LUMEN_CHECK_EQ( V.X, 100.0F );
    }

    LUMEN_TEST( Vec_Components, Vec3WidthHeightDepthAliasesXYZ )
    {
        Maths::FVec3u V( 4U, 8U, 2U );
        LUMEN_CHECK_EQ( V.Width, 4U );
        LUMEN_CHECK_EQ( V.Height, 8U );
        LUMEN_CHECK_EQ( V.Depth, 2U );

        V.Height = 100U;
        LUMEN_CHECK_EQ( V.Y, 100U );
        LUMEN_CHECK_EQ( V.Data[1], 100U );

        V.Depth = 9U;
        LUMEN_CHECK_EQ( V.Z, 9U );
        LUMEN_CHECK_EQ( V.Data[2], 9U );
    }

    LUMEN_TEST( Vec_Components, DataArray )
    {
        Maths::FVec4f V( 1.0F, 2.0F, 3.0F, 4.0F );
        LUMEN_CHECK_EQ( V.Data[0], 1.0F );
        LUMEN_CHECK_EQ( V.Data[1], 2.0F );
        LUMEN_CHECK_EQ( V.Data[2], 3.0F );
        LUMEN_CHECK_EQ( V.Data[3], 4.0F );

        V.Data[2] = 33.0F;
        LUMEN_CHECK_EQ( V.Z, 33.0F );
    }

    LUMEN_TEST( Vec_Components, SizeMatchesDimension )
    {
        static_assert( sizeof( Maths::FVec2f ) == sizeof( Float32 ) * 2 );
        static_assert( sizeof( Maths::FVec3f ) == sizeof( Float32 ) * 3 );
        static_assert( sizeof( Maths::FVec4f ) == sizeof( Float32 ) * 4 );
        static_assert( sizeof( Maths::FVec2d ) == sizeof( Float64 ) * 2 );
    }

    /**
     *  Comparison
     */

    LUMEN_TEST( Vec_Compare, EqualVectors )
    {
        const Maths::FVec3f A( 1.0F, 2.0F, 3.0F );
        const Maths::FVec3f B( 1.0F, 2.0F, 3.0F );

        LUMEN_CHECK_TRUE( A == B );
        LUMEN_CHECK_FALSE( A != B );
    }

    LUMEN_TEST( Vec_Compare, DifferentInOneComponent )
    {
        const Maths::FVec3f A( 1.0F, 2.0F, 3.0F );
        const Maths::FVec3f B( 1.0F, 2.0F, 3.0001F );

        LUMEN_CHECK_FALSE( A == B );
        LUMEN_CHECK_TRUE( A != B );
    }

    LUMEN_TEST( Vec_Compare, DifferentInEveryComponent )
    {
        const Maths::FVec3f A( 1.0F, 2.0F, 3.0F );
        const Maths::FVec3f B( 4.0F, 5.0F, 6.0F );

        LUMEN_CHECK_FALSE( A == B );
        LUMEN_CHECK_TRUE( A != B );
    }

    LUMEN_TEST( Vec_Compare, NaNNotEqual )
    {
        const Float32 Nan = std::numeric_limits<Float32>::quiet_NaN();
        const Maths::FVec3f A( Nan, 0.0F, 0.0F );
        const Maths::FVec3f B( Nan, 0.0F, 0.0F );

        /** operator== does per-component ==, and NaN != NaN. */
        LUMEN_CHECK_FALSE( A == B );
        LUMEN_CHECK_TRUE( A != B );
    }

    LUMEN_TEST( Vec_Compare, NegativeZeroEqualsPositiveZero )
    {
        /** IEEE-754: -0.0 == 0.0 */
        const Maths::FVec2f A( -0.0F, 0.0F );
        const Maths::FVec2f B( 0.0F, -0.0F );
        LUMEN_CHECK_TRUE( A == B );
    }

    LUMEN_TEST( Vec_Compare, ThreeWayEqual )
    {
        const Maths::FVec3i A( 1, 2, 3 );
        const Maths::FVec3i B( 1, 2, 3 );

        LUMEN_CHECK_TRUE( ( A <=> B ) == 0 );
        LUMEN_CHECK_FALSE( A < B );
        LUMEN_CHECK_FALSE( A > B );
        LUMEN_CHECK_TRUE( A <= B );
        LUMEN_CHECK_TRUE( A >= B );
    }

    LUMEN_TEST( Vec_Compare, ThreeWayFirstDifferingComponentDecides )
    {
        /** Lexicographic: the first differing component dominates later ones. */
        const Maths::FVec3i Small( 1, 99, 99 );
        const Maths::FVec3i Large( 2, 0, 0 );

        LUMEN_CHECK_TRUE( ( Small <=> Large ) < 0 );
        LUMEN_CHECK_TRUE( ( Large <=> Small ) > 0 );
        LUMEN_CHECK_TRUE( Small < Large );
        LUMEN_CHECK_TRUE( Large > Small );
    }

    LUMEN_TEST( Vec_Compare, ThreeWayLaterComponentDecides )
    {
        const Maths::FVec3i Small( 1, 2, 3 );
        const Maths::FVec3i Middle( 1, 2, 0 );
        const Maths::FVec3i Large( 1, 2, 4 );

        LUMEN_CHECK_TRUE( ( Small <=> Large ) < 0 );
        LUMEN_CHECK_TRUE( ( Middle <=> Large ) < 0 );
        LUMEN_CHECK_TRUE( ( Large <=> Middle ) > 0 );
    }

    LUMEN_TEST( Vec_Compare, ThreeWayAllDimensions )
    {
        LUMEN_CHECK_TRUE( ( Maths::FVec2i( 1, 2 ) <=> Maths::FVec2i( 1, 3 ) ) < 0 );
        LUMEN_CHECK_TRUE( ( Maths::FVec3i( 1, 2, 3 ) <=> Maths::FVec3i( 1, 2, 3 ) ) == 0 );
        LUMEN_CHECK_TRUE( ( Maths::FVec4i( 1, 2, 3, 4 ) <=> Maths::FVec4i( 1, 2, 3, 5 ) ) < 0 );
    }

    LUMEN_TEST( Vec_Compare, ThreeWayUnsignedAndNegative )
    {
        LUMEN_CHECK_TRUE( ( Maths::FVec3u( 1U, 2U, 3U ) <=> Maths::FVec3u( 1U, 2U, 4U ) ) < 0 );
        LUMEN_CHECK_TRUE( ( Maths::FVec3i( -1, 0, 0 ) <=> Maths::FVec3i( 0, 0, 0 ) ) < 0 );
    }

    LUMEN_TEST( Vec_Compare, ThreeWayFloatPartialOrdering )
    {
        const Maths::FVec3f Small( 1.0F, 2.0F, 3.0F );
        const Maths::FVec3f Large( 1.0F, 2.0F, 4.0F );
        const Maths::FVec3f Same( 1.0F, 2.0F, 3.0F );

        LUMEN_CHECK_TRUE( ( Small <=> Large ) < 0 );
        LUMEN_CHECK_TRUE( ( Large <=> Small ) > 0 );
        LUMEN_CHECK_TRUE( ( Small <=> Same ) == 0 );
    }

    LUMEN_TEST( Vec_Compare, ThreeWayNaNIsUnordered )
    {
        const Float32 Nan = std::numeric_limits<Float32>::quiet_NaN();
        const Maths::FVec3f A( 1.0F, Nan, 3.0F );
        const Maths::FVec3f B( 1.0F, 2.0F, 3.0F );

        /** partial_ordering with NaN is unordered: it compares equal to none of <, >, ==. */
        const auto Result = A <=> B;
        LUMEN_CHECK_FALSE( Result == 0 );
        LUMEN_CHECK_FALSE( Result < 0 );
        LUMEN_CHECK_FALSE( Result > 0 );
    }

    LUMEN_TEST( Vec_Compare, ThreeWayConstexpr )
    {
        constexpr Maths::FVec3i A( 1, 2, 3 );
        constexpr Maths::FVec3i B( 1, 2, 4 );

        static_assert( ( A <=> B ) < 0 );
        static_assert( ( B <=> A ) > 0 );
        static_assert( ( A <=> A ) == 0 );
        static_assert( A < B );
    }

    /**
     *  Arithmetic with another vector
     */

    LUMEN_TEST( Vec_Arith, Add )
    {
        const Maths::FVec3f A( 1.0F, 2.0F, 3.0F );
        const Maths::FVec3f B( 10.0F, 20.0F, 30.0F );
        const Maths::FVec3f R = A + B;

        LUMEN_CHECK_EQ( R.X, 11.0F );
        LUMEN_CHECK_EQ( R.Y, 22.0F );
        LUMEN_CHECK_EQ( R.Z, 33.0F );
    }

    LUMEN_TEST( Vec_Arith, Subtract )
    {
        const Maths::FVec3f A( 10.0F, 20.0F, 30.0F );
        const Maths::FVec3f B( 1.0F, 2.0F, 3.0F );
        const Maths::FVec3f R = A - B;

        LUMEN_CHECK_EQ( R.X, 9.0F );
        LUMEN_CHECK_EQ( R.Y, 18.0F );
        LUMEN_CHECK_EQ( R.Z, 27.0F );
    }

    LUMEN_TEST( Vec_Arith, ComponentWiseMultiply )
    {
        const Maths::FVec3f A( 2.0F, 3.0F, 4.0F );
        const Maths::FVec3f B( 5.0F, 6.0F, 7.0F );
        const Maths::FVec3f R = A * B;

        LUMEN_CHECK_EQ( R.X, 10.0F );
        LUMEN_CHECK_EQ( R.Y, 18.0F );
        LUMEN_CHECK_EQ( R.Z, 28.0F );
    }

    LUMEN_TEST( Vec_Arith, ComponentWiseDivide )
    {
        const Maths::FVec3f A( 10.0F, 20.0F, 30.0F );
        const Maths::FVec3f B( 2.0F, 5.0F, 10.0F );
        const Maths::FVec3f R = A / B;

        LUMEN_CHECK_EQ( R.X, 5.0F );
        LUMEN_CHECK_EQ( R.Y, 4.0F );
        LUMEN_CHECK_EQ( R.Z, 3.0F );
    }

    LUMEN_TEST( Vec_Arith, AddSubDifferentSizes )
    {
        const Maths::FVec2f A2( 1.0F, 2.0F );
        const Maths::FVec2f B2( 3.0F, 4.0F );
        LUMEN_CHECK_TRUE( ( A2 + B2 ) == Maths::FVec2f( 4.0F, 6.0F ) );

        const Maths::FVec4f A4( 1.0F, 2.0F, 3.0F, 4.0F );
        const Maths::FVec4f B4( 5.0F, 6.0F, 7.0F, 8.0F );
        LUMEN_CHECK_TRUE( ( A4 + B4 ) == Maths::FVec4f( 6.0F, 8.0F, 10.0F, 12.0F ) );
    }

    /**
     *  Arithmetic with a scalar
     */

    LUMEN_TEST( Vec_Scalar, Add )
    {
        const Maths::FVec3f V( 1.0F, 2.0F, 3.0F );
        const Maths::FVec3f R = V + 10.0F;

        LUMEN_CHECK_EQ( R.X, 11.0F );
        LUMEN_CHECK_EQ( R.Y, 12.0F );
        LUMEN_CHECK_EQ( R.Z, 13.0F );
    }

    LUMEN_TEST( Vec_Scalar, Subtract )
    {
        const Maths::FVec3f V( 10.0F, 20.0F, 30.0F );
        const Maths::FVec3f R = V - 5.0F;

        LUMEN_CHECK_EQ( R.X, 5.0F );
        LUMEN_CHECK_EQ( R.Y, 15.0F );
        LUMEN_CHECK_EQ( R.Z, 25.0F );
    }

    LUMEN_TEST( Vec_Scalar, Multiply )
    {
        const Maths::FVec3f V( 1.0F, 2.0F, 3.0F );
        const Maths::FVec3f R = V * 4.0F;

        LUMEN_CHECK_EQ( R.X, 4.0F );
        LUMEN_CHECK_EQ( R.Y, 8.0F );
        LUMEN_CHECK_EQ( R.Z, 12.0F );
    }

    LUMEN_TEST( Vec_Scalar, Divide )
    {
        const Maths::FVec3f V( 4.0F, 8.0F, 12.0F );
        const Maths::FVec3f R = V / 2.0F;

        LUMEN_CHECK_EQ( R.X, 2.0F );
        LUMEN_CHECK_EQ( R.Y, 4.0F );
        LUMEN_CHECK_EQ( R.Z, 6.0F );
    }

    LUMEN_TEST( Vec_Scalar, DivideUsesReciprocal )
    {
        const Maths::FVec3f V( 12.0F, 24.0F, 36.0F );
        const Maths::FVec3f R = V / 3.0F;

        LUMEN_CHECK_TRUE( Maths::IsEqual( R.X, 4.0F ) );
        LUMEN_CHECK_TRUE( Maths::IsEqual( R.Y, 8.0F ) );
        LUMEN_CHECK_TRUE( Maths::IsEqual( R.Z, 12.0F ) );
    }

    /**
     *  Compound assignment operators
     */

    LUMEN_TEST( Vec_Compound, AddAssign )
    {
        Maths::FVec3f V( 1.0F, 2.0F, 3.0F );
        V += Maths::FVec3f( 10.0F, 20.0F, 30.0F );
        LUMEN_CHECK_TRUE( V == Maths::FVec3f( 11.0F, 22.0F, 33.0F ) );
    }

    LUMEN_TEST( Vec_Compound, SubAssign )
    {
        Maths::FVec3f V( 11.0F, 22.0F, 33.0F );
        V -= Maths::FVec3f( 1.0F, 2.0F, 3.0F );
        LUMEN_CHECK_TRUE( V == Maths::FVec3f( 10.0F, 20.0F, 30.0F ) );
    }

    LUMEN_TEST( Vec_Compound, MulAssign )
    {
        Maths::FVec3f V( 2.0F, 3.0F, 4.0F );
        V *= Maths::FVec3f( 5.0F, 6.0F, 7.0F );
        LUMEN_CHECK_TRUE( V == Maths::FVec3f( 10.0F, 18.0F, 28.0F ) );
    }

    LUMEN_TEST( Vec_Compound, DivAssign )
    {
        Maths::FVec3f V( 10.0F, 20.0F, 30.0F );
        V /= Maths::FVec3f( 2.0F, 5.0F, 10.0F );
        LUMEN_CHECK_TRUE( V == Maths::FVec3f( 5.0F, 4.0F, 3.0F ) );
    }

    LUMEN_TEST( Vec_Compound, Chained )
    {
        Maths::FVec3f V( 1.0F, 2.0F, 3.0F );
        V += Maths::FVec3f( 1.0F, 1.0F, 1.0F );
        V *= Maths::FVec3f( 2.0F, 2.0F, 2.0F );
        LUMEN_CHECK_TRUE( V == Maths::FVec3f( 4.0F, 6.0F, 8.0F ) );
    }

    /**
     *  Unary negation
     */

    LUMEN_TEST( Vec_Unary, Negate )
    {
        const Maths::FVec3f V( 1.0F, -2.0F, 3.5F );
        const Maths::FVec3f R = -V;

        LUMEN_CHECK_EQ( R.X, -1.0F );
        LUMEN_CHECK_EQ( R.Y, 2.0F );
        LUMEN_CHECK_EQ( R.Z, -3.5F );
    }

    LUMEN_TEST( Vec_Unary, NegateZero )
    {
        const Maths::FVec3f V( 0.0F );
        const Maths::FVec3f R = -V;

        /** -0.0F == 0.0F, so equality holds. */
        LUMEN_CHECK_TRUE( R == V );
    }

    LUMEN_TEST( Vec_Unary, DoubleNegationReturnsOriginal )
    {
        const Maths::FVec3f V( 1.0F, -2.0F, 3.0F );
        LUMEN_CHECK_TRUE( -( -V ) == V );
    }

    /**
     *  Dot product
     */

    LUMEN_TEST( Vec_Dot, OrthogonalIsZero )
    {
        LUMEN_CHECK_EQ( Maths::FVec3f( 1.0F, 0.0F, 0.0F ).Dot( Maths::FVec3f( 0.0F, 1.0F, 0.0F ) ), 0.0F );
        LUMEN_CHECK_EQ( Maths::FVec3f( 1.0F, 0.0F, 0.0F ).Dot( Maths::FVec3f( 0.0F, 0.0F, 1.0F ) ), 0.0F );
    }

    LUMEN_TEST( Vec_Dot, SelfDotIsLengthSquared )
    {
        const Maths::FVec3f V( 3.0F, 4.0F, 0.0F );
        LUMEN_CHECK_EQ( V.Dot( V ), 25.0F );
    }

    LUMEN_TEST( Vec_Dot, KnownValues )
    {
        const Maths::FVec3f A( 1.0F, 2.0F, 3.0F );
        const Maths::FVec3f B( 4.0F, 5.0F, 6.0F );

        /** 1*4 + 2*5 + 3*6 = 4 + 10 + 18 = 32 */
        LUMEN_CHECK_EQ( A.Dot( B ), 32.0F );
        LUMEN_CHECK_EQ( B.Dot( A ), 32.0F );
    }

    LUMEN_TEST( Vec_Dot, NegativeHandled )
    {
        const Maths::FVec3f A( -1.0F, -2.0F, -3.0F );
        const Maths::FVec3f B( 1.0F, 2.0F, 3.0F );

        /** -(1+4+9) = -14 */
        LUMEN_CHECK_EQ( A.Dot( B ), -14.0F );
    }

    LUMEN_TEST( Vec_Dot, Vec2AndVec4 )
    {
        LUMEN_CHECK_EQ( Maths::FVec2f( 3.0F, 4.0F ).Dot( Maths::FVec2f( 1.0F, 1.0F ) ), 7.0F );
        LUMEN_CHECK_EQ( Maths::FVec4f( 1.0F, 1.0F, 1.0F, 1.0F ).Dot( Maths::FVec4f( 1.0F, 2.0F, 3.0F, 4.0F ) ), 10.0F );
    }

    LUMEN_TEST( Vec_Dot, Symmetry )
    {
        const Maths::FVec3f A( 1.5F, -2.5F, 3.5F );
        const Maths::FVec3f B( -4.5F, 5.5F, 6.5F );
        LUMEN_CHECK_TRUE( Maths::IsEqual( A.Dot( B ), B.Dot( A ) ) );
    }

    /**
     *  Cross product (Dim == 3 only)
     */

    LUMEN_TEST( Vec_Cross, XCrossYEqualsZ )
    {
        const Maths::FVec3f X( 1.0F, 0.0F, 0.0F );
        const Maths::FVec3f Y( 0.0F, 1.0F, 0.0F );
        const Maths::FVec3f R = X.Cross( Y );

        LUMEN_CHECK_TRUE( R == Maths::FVec3f( 0.0F, 0.0F, 1.0F ) );
    }

    LUMEN_TEST( Vec_Cross, YCrossXEqualsMinusZ )
    {
        const Maths::FVec3f X( 1.0F, 0.0F, 0.0F );
        const Maths::FVec3f Y( 0.0F, 1.0F, 0.0F );
        const Maths::FVec3f R = Y.Cross( X );

        LUMEN_CHECK_TRUE( R == Maths::FVec3f( 0.0F, 0.0F, -1.0F ) );
    }

    LUMEN_TEST( Vec_Cross, ZCrossXEqualsY )
    {
        const Maths::FVec3f X( 1.0F, 0.0F, 0.0F );
        const Maths::FVec3f Z( 0.0F, 0.0F, 1.0F );
        LUMEN_CHECK_TRUE( Z.Cross( X ) == Maths::FVec3f( 0.0F, 1.0F, 0.0F ) );
    }

    LUMEN_TEST( Vec_Cross, ParallelGivesZero )
    {
        const Maths::FVec3f A( 1.0F, 2.0F, 3.0F );
        const Maths::FVec3f B( 2.0F, 4.0F, 6.0F );
        const Maths::FVec3f R = A.Cross( B );

        LUMEN_CHECK_TRUE( R == Maths::FVec3f( 0.0F, 0.0F, 0.0F ) );
    }

    LUMEN_TEST( Vec_Cross, KnownValue )
    {
        const Maths::FVec3f A( 1.0F, 2.0F, 3.0F );
        const Maths::FVec3f B( 4.0F, 5.0F, 6.0F );

        /** A x B = (2*6 - 3*5, 3*4 - 1*6, 1*5 - 2*4) = (12-15, 12-6, 5-8) = (-3, 6, -3) */
        const Maths::FVec3f R = A.Cross( B );
        LUMEN_CHECK_EQ( R.X, -3.0F );
        LUMEN_CHECK_EQ( R.Y, 6.0F );
        LUMEN_CHECK_EQ( R.Z, -3.0F );
    }

    LUMEN_TEST( Vec_Cross, AntiCommutative )
    {
        const Maths::FVec3f A( 1.0F, 2.0F, 3.0F );
        const Maths::FVec3f B( 4.0F, 5.0F, 6.0F );
        LUMEN_CHECK_TRUE( A.Cross( B ) == -( B.Cross( A ) ) );
    }

    LUMEN_TEST( Vec_Cross, OrthogonalToBothOperands )
    {
        const Maths::FVec3f A( 3.0F, -1.0F, 2.0F );
        const Maths::FVec3f B( 1.0F, 5.0F, -2.0F );
        const Maths::FVec3f C = A.Cross( B );

        LUMEN_CHECK_TRUE( Maths::IsEqual( C.Dot( A ), 0.0F ) );
        LUMEN_CHECK_TRUE( Maths::IsEqual( C.Dot( B ), 0.0F ) );
    }

    /**
     *  Length, LengthSquared
     */

    LUMEN_TEST( Vec_Length, Zero )
    {
        LUMEN_CHECK_EQ( Maths::FVec3f( 0.0F ).Length(), 0.0F );
        LUMEN_CHECK_EQ( Maths::FVec3f( 0.0F ).LengthSquared(), 0.0F );
    }

    LUMEN_TEST( Vec_Length, UnitAxis )
    {
        LUMEN_CHECK_EQ( Maths::FVec3f( 1.0F, 0.0F, 0.0F ).Length(), 1.0F );
        LUMEN_CHECK_EQ( Maths::FVec3f( 0.0F, 1.0F, 0.0F ).Length(), 1.0F );
        LUMEN_CHECK_EQ( Maths::FVec3f( 0.0F, 0.0F, 1.0F ).Length(), 1.0F );
    }

    LUMEN_TEST( Vec_Length, ThreeFourFive )
    {
        const Maths::FVec2f V( 3.0F, 4.0F );
        LUMEN_CHECK_EQ( V.Length(), 5.0F );
        LUMEN_CHECK_EQ( V.LengthSquared(), 25.0F );
    }

    LUMEN_TEST( Vec_Length, LengthIsSqrtOfLengthSquared )
    {
        const Maths::FVec3f V( 2.0F, 3.0F, 6.0F );
        /** Scaled computation: equal to sqrt(LengthSquared) within a few ulp, not bit-exact. */
        LUMEN_CHECK_TRUE( std::fabs( V.Length() - std::sqrt( V.LengthSquared() ) ) < 1.0E-6F );
    }

    LUMEN_TEST( Vec_Length, LengthSquaredIsDotSelf )
    {
        const Maths::FVec3f V( 1.5F, -2.5F, 3.5F );
        LUMEN_CHECK_TRUE( Maths::IsEqual( V.LengthSquared(), V.Dot( V ) ) );
    }

    LUMEN_TEST( Vec_Length, Vec4 )
    {
        const Maths::FVec4f V( 1.0F, 2.0F, 2.0F, 4.0F );
        /** 1 + 4 + 4 + 16 = 25, sqrt = 5 */
        LUMEN_CHECK_EQ( V.LengthSquared(), 25.0F );
        LUMEN_CHECK_EQ( V.Length(), 5.0F );
    }

    LUMEN_TEST( Vec_Length, Double )
    {
        const Maths::FVec3d V( 3.0, 4.0, 12.0 );
        /** 9 + 16 + 144 = 169, sqrt = 13 */
        LUMEN_CHECK_TRUE( Maths::IsEqual( V.Length(), 13.0 ) );
    }

    /**
     *  Normalize
     */

    LUMEN_TEST( Vec_Normalize, UnitStaysUnit )
    {
        const Maths::FVec3f V( 1.0F, 0.0F, 0.0F );
        const Maths::FVec3f R = V.Normalize();

        LUMEN_CHECK_TRUE( R == V );
    }

    LUMEN_TEST( Vec_Normalize, ThreeFourFive )
    {
        const Maths::FVec2f V( 3.0F, 4.0F );
        const Maths::FVec2f R = V.Normalize();

        LUMEN_CHECK_TRUE( Maths::IsEqual( R.X, 0.6F ) );
        LUMEN_CHECK_TRUE( Maths::IsEqual( R.Y, 0.8F ) );
        LUMEN_CHECK_TRUE( Maths::IsEqual( R.Length(), 1.0F, 1.0e-4F ) );
    }

    LUMEN_TEST( Vec_Normalize, ZeroReturnsZero )
    {
        const Maths::FVec3f Z( 0.0F );
        const Maths::FVec3f R = Z.Normalize();

        /** Guarded by Len > 0 in the implementation. */
        LUMEN_CHECK_TRUE( R == Z );
    }

    LUMEN_TEST( Vec_Normalize, PreservesDirection )
    {
        const Maths::FVec3f V( 2.0F, 0.0F, 0.0F );
        const Maths::FVec3f R = V.Normalize();

        LUMEN_CHECK_TRUE( Maths::IsEqual( R.X, 1.0F ) );
        LUMEN_CHECK_TRUE( Maths::IsEqual( R.Y, 0.0F ) );
        LUMEN_CHECK_TRUE( Maths::IsEqual( R.Z, 0.0F ) );
    }

    LUMEN_TEST( Vec_Normalize, NegativeComponents )
    {
        const Maths::FVec3f V( -3.0F, 0.0F, 4.0F );
        const Maths::FVec3f R = V.Normalize();

        LUMEN_CHECK_TRUE( Maths::IsEqual( R.X, -0.6F ) );
        LUMEN_CHECK_TRUE( Maths::IsEqual( R.Y, 0.0F ) );
        LUMEN_CHECK_TRUE( Maths::IsEqual( R.Z, 0.8F ) );
        LUMEN_CHECK_TRUE( Maths::IsEqual( R.Length(), 1.0F, 1.0e-4F ) );
    }

    LUMEN_TEST( Vec_Normalize, Idempotent )
    {
        const Maths::FVec3f V( 1.0F, 2.0F, 3.0F );
        const Maths::FVec3f N  = V.Normalize();
        const Maths::FVec3f NN = N.Normalize();

        LUMEN_CHECK_TRUE( Maths::IsEqual( N.X, NN.X ) );
        LUMEN_CHECK_TRUE( Maths::IsEqual( N.Y, NN.Y ) );
        LUMEN_CHECK_TRUE( Maths::IsEqual( N.Z, NN.Z ) );
    }

    LUMEN_TEST( Vec_Normalize, DoesNotModifyOriginal )
    {
        const Maths::FVec3f V( 3.0F, 4.0F, 0.0F );
        static_cast<void>( V.Normalize() );

        LUMEN_CHECK_TRUE( V == Maths::FVec3f( 3.0F, 4.0F, 0.0F ) );
    }

    /**
     *  NormalizePlane (free function)
     */

    LUMEN_TEST( Vec_NormalizePlane, UnitPlaneUnchanged )
    {
        const Maths::FVec4f P( 1.0F, 0.0F, 0.0F, 5.0F );
        const Maths::FVec4f R = Maths::NormalizePlane( P );

        LUMEN_CHECK_TRUE( Maths::IsEqual( R.X, 1.0F ) );
        LUMEN_CHECK_TRUE( Maths::IsEqual( R.Y, 0.0F ) );
        LUMEN_CHECK_TRUE( Maths::IsEqual( R.Z, 0.0F ) );
        LUMEN_CHECK_TRUE( Maths::IsEqual( R.W, 5.0F ) );
    }

    LUMEN_TEST( Vec_NormalizePlane, ScalesAllComponentsByInvMagnitude )
    {
        /** Length of the xyz part is 5; each component is scaled by 1/5. */
        const Maths::FVec4f P( 3.0F, 4.0F, 0.0F, 10.0F );
        const Maths::FVec4f R = Maths::NormalizePlane( P );

        LUMEN_CHECK_TRUE( Maths::IsEqual( R.X, 0.6F ) );
        LUMEN_CHECK_TRUE( Maths::IsEqual( R.Y, 0.8F ) );
        LUMEN_CHECK_TRUE( Maths::IsEqual( R.Z, 0.0F ) );
        /** W is scaled too (this is the "distance" of the plane). */
        LUMEN_CHECK_TRUE( Maths::IsEqual( R.W, 2.0F ) );
    }

    LUMEN_TEST( Vec_NormalizePlane, ZeroPlaneUnchanged )
    {
        /** Zero normal → returns the plane untouched. */
        const Maths::FVec4f P( 0.0F, 0.0F, 0.0F, 42.0F );
        const Maths::FVec4f R = Maths::NormalizePlane( P );

        LUMEN_CHECK_TRUE( Maths::IsEqual( R.X, 0.0F ) );
        LUMEN_CHECK_TRUE( Maths::IsEqual( R.Y, 0.0F ) );
        LUMEN_CHECK_TRUE( Maths::IsEqual( R.Z, 0.0F ) );
        LUMEN_CHECK_TRUE( Maths::IsEqual( R.W, 42.0F ) );
    }

    LUMEN_TEST( Vec_NormalizePlane, NearlyZeroPlaneIsNormalized )
    {
        /** No epsilon threshold anymore: any finite non-zero normal renormalises (the scaled length path). */
        const Float32 Tiny = std::numeric_limits<Float32>::epsilon() * 0.5F;
        const Maths::FVec4f P( Tiny, Tiny, Tiny, 1.0F );
        const Maths::FVec4f R = Maths::NormalizePlane( P );

        const Float32 ExpectedComponent = 1.0F / std::sqrt( 3.0F );
        LUMEN_CHECK_TRUE( std::fabs( R.X - ExpectedComponent ) < 1.0E-6F );
        LUMEN_CHECK_TRUE( std::fabs( R.W - ( 1.0F / ( std::sqrt( 3.0F ) * Tiny ) ) ) < 1.0F );
    }

    LUMEN_TEST( Vec_NormalizePlane, ResultHasUnitNormal )
    {
        const Maths::FVec4f P( 3.0F, 4.0F, 12.0F, 7.0F );
        const Maths::FVec4f R = Maths::NormalizePlane( P );

        const Maths::FVec3f N( R.X, R.Y, R.Z );
        LUMEN_CHECK_TRUE( Maths::IsEqual( N.Length(), 1.0F, 1.0e-4F ) );
    }

    /**
     *  Type promotion / integer vectors
     */

    LUMEN_TEST( Vec_Ints, AddSub )
    {
        const Maths::FVec3i A( 10, 20, 30 );
        const Maths::FVec3i B( 1, 2, 3 );

        LUMEN_CHECK_TRUE( ( A + B ) == Maths::FVec3i( 11, 22, 33 ) );
        LUMEN_CHECK_TRUE( ( A - B ) == Maths::FVec3i( 9, 18, 27 ) );
    }

    LUMEN_TEST( Vec_Ints, MulDivTruncate )
    {
        const Maths::FVec3i A( 7, 8, 9 );
        const Maths::FVec3i B( 2, 3, 4 );

        /** Integer division truncates toward zero. */
        LUMEN_CHECK_TRUE( ( A / B ) == Maths::FVec3i( 3, 2, 2 ) );
        LUMEN_CHECK_TRUE( ( A * B ) == Maths::FVec3i( 14, 24, 36 ) );
    }

    LUMEN_TEST( Vec_Ints, ScalarArithmetic )
    {
        const Maths::FVec3i A( 1, 2, 3 );
        LUMEN_CHECK_TRUE( ( A * 3 ) == Maths::FVec3i( 3, 6, 9 ) );
        LUMEN_CHECK_TRUE( ( A + 1 ) == Maths::FVec3i( 2, 3, 4 ) );
    }

    LUMEN_TEST( Vec_Ints, LengthSquared )
    {
        LUMEN_CHECK_EQ( Maths::FVec3i( 1, 2, 3 ).LengthSquared(), 14 );
    }

    LUMEN_TEST( Vec_Ints, NormalizeProducesZeroForUnitSizedVecs )
    {
        /** Int32 normalize uses integer division: 3 / 3 = 1, but 4 / 5 = 0 ... */
        /** This test locks in the *actual* current behaviour of integer vectors. */
        const Maths::FVec3i V( 3, 0, 0 );
        const Maths::FVec3i R = V.Normalize();

        LUMEN_CHECK_EQ( R.X, 1 );
        LUMEN_CHECK_EQ( R.Y, 0 );
        LUMEN_CHECK_EQ( R.Z, 0 );
    }

    /**
     *  Compile-time arithmetic (constexpr sanity)
     */

    LUMEN_TEST( Vec_Constexpr, ConstructionAndOps )
    {
        constexpr Maths::FVec3f A( 1.0F, 2.0F, 3.0F );
        constexpr Maths::FVec3f B( 4.0F, 5.0F, 6.0F );
        constexpr Maths::FVec3f Sum  = A + B;
        constexpr Maths::FVec3f Diff = B - A;
        constexpr Float32 Dot        = A.Dot( B );
        constexpr Float32 LenSq      = A.LengthSquared();

        static_assert( Sum.Data[0] == 5.0F and Sum.Data[1] == 7.0F and Sum.Data[2] == 9.0F );
        static_assert( Diff.Data[0] == 3.0F and Diff.Data[1] == 3.0F and Diff.Data[2] == 3.0F );
        static_assert( Dot == 32.0F );
        static_assert( LenSq == 14.0F );
    }

    LUMEN_TEST( Vec_Constexpr, Cross )
    {
        constexpr Maths::FVec3f X( 1.0F, 0.0F, 0.0F );
        constexpr Maths::FVec3f Y( 0.0F, 1.0F, 0.0F );
        constexpr Maths::FVec3f Z = X.Cross( Y );

        static_assert( Z.Data[0] == 0.0F and Z.Data[1] == 0.0F and Z.Data[2] == 1.0F );
    }

    /**
     *  NormalizeOr / IsFinite
     */

    LUMEN_TEST( Vec_NormalizeOr, NonZeroVectorIsNormalized )
    {
        const Maths::FVec3f Fallback( 0.0F, 0.0F, 1.0F );
        const Maths::FVec3f R = Maths::FVec3f( 3.0F, 0.0F, 0.0F ).NormalizeOr( Fallback );

        LUMEN_CHECK_TRUE( std::fabs( R.X - 1.0F ) < 1.0E-6F );
        LUMEN_CHECK_EQ( R.Y, 0.0F );
        LUMEN_CHECK_EQ( R.Z, 0.0F );
    }

    LUMEN_TEST( Vec_NormalizeOr, ZeroVectorReturnsFallback )
    {
        const Maths::FVec3f Fallback( 0.0F, 1.0F, 0.0F );
        const Maths::FVec3f R = Maths::FVec3f( 0.0F, 0.0F, 0.0F ).NormalizeOr( Fallback );

        LUMEN_CHECK_TRUE( R == Fallback );
    }

    LUMEN_TEST( Vec_IsFinite, FiniteVectorsPass )
    {
        LUMEN_CHECK_TRUE( Maths::FVec3f( 1.0F, 2.0F, 3.0F ).IsFinite() );
        LUMEN_CHECK_TRUE( Maths::FVec4f( 1.0F, 2.0F, 3.0F, 4.0F ).IsFinite() );
        LUMEN_CHECK_TRUE( Maths::FVec2f( 1.0F, 2.0F ).IsFinite() );
    }

    LUMEN_TEST( Vec_IsFinite, EveryLaneIsChecked )
    {
        const Float32 NaN = std::numeric_limits<Float32>::quiet_NaN();
        const Float32 Inf = std::numeric_limits<Float32>::infinity();

        LUMEN_CHECK_FALSE( Maths::FVec3f( NaN, 0.0F, 0.0F ).IsFinite() );
        LUMEN_CHECK_FALSE( Maths::FVec3f( 0.0F, NaN, 0.0F ).IsFinite() );
        LUMEN_CHECK_FALSE( Maths::FVec3f( 0.0F, 0.0F, NaN ).IsFinite() );
        LUMEN_CHECK_FALSE( Maths::FVec4f( 0.0F, 0.0F, 0.0F, Inf ).IsFinite() );
        LUMEN_CHECK_FALSE( Maths::FVec2f( 0.0F, Inf ).IsFinite() );
    }

    /**
     *  Scaled length computations (overflow/underflow-safe)
     */

    LUMEN_TEST( Vec_Length, ExtremeMagnitudes )
    {
        /** Raw Float32 squaring underflows 1e-25 to 0 and overflows 1e20 to inf; the scaled path must not. */
        LUMEN_CHECK_TRUE( Maths::IsEqual( Maths::FVec3f( 1.0E-25F, 0.0F, 0.0F ).Length(), 1.0E-25F, 1.0E-32F ) );
        LUMEN_CHECK_TRUE( Maths::IsEqual( Maths::FVec3f( 1.0E20F, 0.0F, 0.0F ).Length(), 1.0E20F, 1.0E13F ) );
        LUMEN_CHECK_TRUE( Maths::IsEqual( Maths::FVec3f( 3.0E20F, 4.0E20F, 0.0F ).Length(), 5.0E20F, 1.0E14F ) );
    }

    LUMEN_TEST( Vec_Normalize, ExtremeMagnitudes )
    {
        const Maths::FVec3f Tiny = Maths::FVec3f( 1.0E-25F, 0.0F, 0.0F ).Normalize();
        LUMEN_CHECK_TRUE( Maths::IsEqual( Tiny.X, 1.0F, 1.0E-6F ) );
        LUMEN_CHECK_TRUE( Maths::IsEqual( Tiny.Length(), 1.0F, 1.0E-4F ) );

        const Maths::FVec3f Huge = Maths::FVec3f( 1.0E20F, 0.0F, 0.0F ).Normalize();
        LUMEN_CHECK_TRUE( Maths::IsEqual( Huge.X, 1.0F, 1.0E-6F ) );
        LUMEN_CHECK_TRUE( Maths::IsEqual( Huge.Length(), 1.0F, 1.0E-4F ) );

        const Maths::FVec3f Huge345 = Maths::FVec3f( 3.0E30F, 4.0E30F, 0.0F ).Normalize();
        LUMEN_CHECK_TRUE( Maths::IsEqual( Huge345.X, 0.6F, 1.0E-6F ) );
        LUMEN_CHECK_TRUE( Maths::IsEqual( Huge345.Y, 0.8F, 1.0E-6F ) );
    }

    LUMEN_TEST( Vec_NormalizeOr, TinyVectorIsNormalizedNotFallback )
    {
        const Maths::FVec3f Fallback( 0.0F, 0.0F, 1.0F );
        const Maths::FVec3f R = Maths::FVec3f( 1.0E-25F, 0.0F, 0.0F ).NormalizeOr( Fallback );

        LUMEN_CHECK_TRUE( Maths::IsEqual( R.X, 1.0F, 1.0E-6F ) );
        LUMEN_CHECK_EQ( R.Z, 0.0F );
    }

    /**
     *  Index access and scalar-on-the-left operators
     */

    LUMEN_TEST( Vec_IndexAccess, ReadsAndWritesComponents )
    {
        Maths::FVec3f V( 1.0F, 2.0F, 3.0F );
        LUMEN_CHECK_EQ( V[0], 1.0F );
        LUMEN_CHECK_EQ( V[2], 3.0F );

        V[1] = 20.0F;
        LUMEN_CHECK_EQ( V.Y, 20.0F );

        const Maths::FVec4f W( 1.0F, 2.0F, 3.0F, 4.0F );
        LUMEN_CHECK_EQ( W[3], 4.0F );
    }

    LUMEN_TEST( Vec_ScalarLeft, MirrorsMemberOperators )
    {
        const Maths::FVec3f V( 1.0F, 2.0F, 4.0F );

        LUMEN_CHECK_TRUE( ( 2.0F * V ) == ( V * 2.0F ) );
        LUMEN_CHECK_TRUE( ( 1.0F + V ) == ( V + 1.0F ) );
        LUMEN_CHECK_TRUE( ( 10.0F - V ) == Maths::FVec3f( 9.0F, 8.0F, 6.0F ) );
        LUMEN_CHECK_TRUE( ( 8.0F / V ) == Maths::FVec3f( 8.0F, 4.0F, 2.0F ) );
    }

    LUMEN_TEST( Vec_ScalarDivision, SubnormalScalarDividesDirectly )
    {
        /** Reciprocal multiplication would compute 1/denorm_min = inf and yield NaN lanes. */
        const Float32 Denorm  = std::numeric_limits<Float32>::denorm_min();
        const Maths::FVec3f R = Maths::FVec3f( Denorm, Denorm, Denorm ) / Denorm;

        LUMEN_CHECK_EQ( R.X, 1.0F );
        LUMEN_CHECK_EQ( R.Y, 1.0F );
        LUMEN_CHECK_EQ( R.Z, 1.0F );
    }

    LUMEN_TEST( Vec_Ints, LengthOfLargeComponents )
    {
        /** Squared components overflow Int32; Length widens to Float64 accumulation. */
        LUMEN_CHECK_EQ( Maths::FVec3i( 600000000, 800000000, 0 ).Length(), 1000000000 );
        LUMEN_CHECK_EQ( Maths::FVec3i( std::numeric_limits<Int32>::max(), 0, 0 ).Length(), std::numeric_limits<Int32>::max() );
    }

    /**
     *  Float64 scaled extremes, Vec4 scaling, huge planes, dimension-1, consteval parity
     */

    LUMEN_TEST( Vec_Double, ScaledLengthAtTinyAndHugeMagnitudes )
    {
        /** Raw Float64 squaring underflows 1e-300 to 0 and overflows 1e300-scale squares to inf;
         *  the scaled path must return the magnitude itself. */
        LUMEN_CHECK_EQ( Maths::FVec3d( 1.0E-300, 0.0, 0.0 ).Length(), 1.0E-300 );
        LUMEN_CHECK_EQ( Maths::FVec3d( 0.0, -1.0E-300, 0.0 ).Length(), 1.0E-300 );

        const Float64 HugeLength = Maths::FVec3d( 3.0E300, 4.0E300, 0.0 ).Length();
        LUMEN_CHECK_TRUE( std::fabs( HugeLength - 5.0E300 ) <= 5.0E300 * 1.0E-15 );
        LUMEN_CHECK_TRUE( Maths::IsFinite( HugeLength ) );

        const Float64 HugeAxis = Maths::FVec3d( 1.0E300, 0.0, 0.0 ).Length();
        LUMEN_CHECK_EQ( HugeAxis, 1.0E300 );
    }

    LUMEN_TEST( Vec_Double, ScaledNormalizeAtTinyAndHugeMagnitudes )
    {
        const Maths::FVec3d Tiny = Maths::FVec3d( 1.0E-300, 0.0, 0.0 ).Normalize();
        LUMEN_CHECK_EQ( Tiny.X, 1.0 );
        LUMEN_CHECK_EQ( Tiny.Y, 0.0 );

        const Maths::FVec3d Huge = Maths::FVec3d( 3.0E300, 4.0E300, 0.0 ).Normalize();
        LUMEN_CHECK_TRUE( std::fabs( Huge.X - 0.6 ) < 1.0E-15 );
        LUMEN_CHECK_TRUE( std::fabs( Huge.Y - 0.8 ) < 1.0E-15 );
        LUMEN_CHECK_TRUE( std::fabs( Huge.Length() - 1.0 ) < 1.0E-12 );

        const Maths::FVec4d Tiny4 = Maths::FVec4d( 0.0, 0.0, -1.0E-300, 0.0 ).Normalize();
        LUMEN_CHECK_EQ( Tiny4.Z, -1.0 );
    }

    LUMEN_TEST( Vec4, ScaledNormalizeAndLength )
    {
        /** Components at 1e30 square to 1e60 (finite, but the 3-4-5-style sums stay exact only scaled). */
        const Maths::FVec4f Huge( 1.0E30F, 2.0E30F, 2.0E30F, 4.0E30F );
        const Maths::FVec4f Normalized = Huge.Normalize();

        LUMEN_CHECK_TRUE( std::fabs( Normalized.X - 0.2F ) < 1.0E-6F );
        LUMEN_CHECK_TRUE( std::fabs( Normalized.Y - 0.4F ) < 1.0E-6F );
        LUMEN_CHECK_TRUE( std::fabs( Normalized.Z - 0.4F ) < 1.0E-6F );
        LUMEN_CHECK_TRUE( std::fabs( Normalized.W - 0.8F ) < 1.0E-6F );
        LUMEN_CHECK_TRUE( std::fabs( Huge.Length() - 5.0E30F ) <= 5.0E30F * 1.0E-6F );

        const Maths::FVec4f Tiny = Maths::FVec4f( 1.0E-30F, 0.0F, 0.0F, 0.0F ).Normalize();
        LUMEN_CHECK_TRUE( std::fabs( Tiny.X - 1.0F ) < 1.0E-6F );
    }

    LUMEN_TEST( Vec_NormalizePlane, HugePlanesKeepFiniteResults )
    {
        const Maths::FVec4d HugeDouble( 3.0E300, 4.0E300, 0.0, 2.5E301 );
        const Maths::FVec4d NormalizedDouble = Maths::NormalizePlane( HugeDouble );

        LUMEN_CHECK_TRUE( std::fabs( NormalizedDouble.X - 0.6 ) < 1.0E-15 );
        LUMEN_CHECK_TRUE( std::fabs( NormalizedDouble.Y - 0.8 ) < 1.0E-15 );
        LUMEN_CHECK_TRUE( std::fabs( NormalizedDouble.W - 5.0 ) < 1.0E-14 );
        LUMEN_CHECK_TRUE( NormalizedDouble.IsFinite() );

        const Maths::FVec4f HugeFloat( 3.0E30F, 4.0E30F, 0.0F, 5.0E30F );
        const Maths::FVec4f NormalizedFloat = Maths::NormalizePlane( HugeFloat );

        LUMEN_CHECK_TRUE( std::fabs( NormalizedFloat.X - 0.6F ) < 1.0E-6F );
        LUMEN_CHECK_TRUE( std::fabs( NormalizedFloat.Y - 0.8F ) < 1.0E-6F );
        LUMEN_CHECK_TRUE( std::fabs( NormalizedFloat.W - 1.0F ) < 1.0E-6F );
    }

    LUMEN_TEST( Vec_DimensionOne, SingleComponentOperations )
    {
        Maths::TVec<Float32, 1> Single( 5.0F );
        LUMEN_CHECK_EQ( Single.Data[0], 5.0F );
        LUMEN_CHECK_EQ( Single.LengthSquared(), 25.0F );
        LUMEN_CHECK_EQ( Single.Dot( Single ), 25.0F );

        Single[0] = -3.0F;
        LUMEN_CHECK_EQ( Single[0], -3.0F );
        LUMEN_CHECK_TRUE( std::fabs( Single.Length() - 3.0F ) < 1.0E-6F );
        LUMEN_CHECK_TRUE( std::fabs( Single.Normalize().Data[0] - -1.0F ) < 1.0E-6F );
        LUMEN_CHECK_TRUE( ( -Single ).Data[0] == 3.0F );
        LUMEN_CHECK_TRUE( ( Single * Float32{ 2 } ).Data[0] == -6.0F );
    }

    LUMEN_TEST( Vec_ConstexprParity, RuntimeResultsMatchConstantEvaluationExactly )
    {
        /** Documented claim: constant evaluation takes the exact scalar path, runtime the SIMD path,
         *  and both must agree bit-for-bit on exactly representable values. */
        constexpr Maths::FVec3f ConstLeft( 1.5F, 2.0F, -4.0F );
        constexpr Maths::FVec3f ConstRight( 0.5F, -2.0F, 3.0F );
        constexpr Maths::FVec3f ConstSum   = ConstLeft + ConstRight;
        constexpr Maths::FVec3f ConstDiff  = ConstLeft - ConstRight;
        constexpr Maths::FVec3f ConstProd  = ConstLeft * ConstRight;
        constexpr Maths::FVec3f ConstQuot  = ConstLeft / ConstRight;
        constexpr Float32 ConstDot         = ConstLeft.Dot( ConstRight );
        constexpr Maths::FVec3f ConstCross = Maths::FVec3f( 2.0F, -1.0F, 0.5F ).Cross( Maths::FVec3f( 1.0F, 3.0F, -2.0F ) );

        static_assert( ConstSum == Maths::FVec3f( 2.0F, 0.0F, -1.0F ) );
        static_assert( ConstDot == -15.25F );
        static_assert( ConstCross == Maths::FVec3f( 0.5F, 4.5F, 7.0F ) );

        const Maths::FVec3f RuntimeSum   = Maths::FVec3f( 1.5F, 2.0F, -4.0F ) + Maths::FVec3f( 0.5F, -2.0F, 3.0F );
        const Maths::FVec3f RuntimeDiff  = Maths::FVec3f( 1.5F, 2.0F, -4.0F ) - Maths::FVec3f( 0.5F, -2.0F, 3.0F );
        const Maths::FVec3f RuntimeProd  = Maths::FVec3f( 1.5F, 2.0F, -4.0F ) * Maths::FVec3f( 0.5F, -2.0F, 3.0F );
        const Maths::FVec3f RuntimeQuot  = Maths::FVec3f( 1.5F, 2.0F, -4.0F ) / Maths::FVec3f( 0.5F, -2.0F, 3.0F );
        const Float32 RuntimeDot         = Maths::FVec3f( 1.5F, 2.0F, -4.0F ).Dot( Maths::FVec3f( 0.5F, -2.0F, 3.0F ) );
        const Maths::FVec3f RuntimeCross = Maths::FVec3f( 2.0F, -1.0F, 0.5F ).Cross( Maths::FVec3f( 1.0F, 3.0F, -2.0F ) );

        LUMEN_CHECK_TRUE( RuntimeSum == ConstSum );
        LUMEN_CHECK_TRUE( RuntimeDiff == ConstDiff );
        LUMEN_CHECK_TRUE( RuntimeProd == ConstProd );
        LUMEN_CHECK_TRUE( RuntimeQuot == ConstQuot );
        LUMEN_CHECK_EQ( RuntimeDot, ConstDot );
        LUMEN_CHECK_TRUE( RuntimeCross == ConstCross );
        LUMEN_CHECK_TRUE( ( -Maths::FVec3f( 1.5F, -2.0F, 4.0F ) ) == Maths::FVec3f( -1.5F, 2.0F, -4.0F ) );

        constexpr Maths::FVec4f Const4( 8.0F, 4.0F, 2.0F, 1.0F );
        constexpr Maths::FVec4f Const4Scaled = Const4 * Float32{ 2 };
        static_assert( Const4Scaled == Maths::FVec4f( 16.0F, 8.0F, 4.0F, 2.0F ) );
        LUMEN_CHECK_TRUE( ( Maths::FVec4f( 8.0F, 4.0F, 2.0F, 1.0F ) * Float32{ 2 } ) == Const4Scaled );
        LUMEN_CHECK_TRUE( ( Float32{ 8 } / Maths::FVec4f( 8.0F, 4.0F, 2.0F, 1.0F ) ) == Maths::FVec4f( 1.0F, 2.0F, 4.0F, 8.0F ) );
        LUMEN_CHECK_EQ( Maths::FVec4f( 1.0F, 2.0F, 3.0F, 4.0F ).LengthSquared(), 30.0F );
    }

    /**
     *  Integral paths at and beyond 32 bits (incl. Safety regression items)
     */

    LUMEN_TEST( Vec_Ints64, LengthClampsAtTypeMaximum )
    {
        /** Regression: Len and MaxType-as-Float64 are both exactly 2^63 for a max component, so a
         *  `>` clamp used to cast 2^63 back to Int64/UInt64 (undefined). Old result: UB. */
        const Maths::TVec<Int64, 3> MaxInt64( std::numeric_limits<Int64>::max(), 0, 0 );
        const Maths::TVec<UInt64, 3> MaxUInt64( std::numeric_limits<UInt64>::max(), 0U, 0U );
        const Maths::TVec<Int64, 3> MinInt64( -std::numeric_limits<Int64>::max(), 0, 0 );

        LUMEN_CHECK_EQ( MaxInt64.Length(), std::numeric_limits<Int64>::max() );
        LUMEN_CHECK_EQ( MaxUInt64.Length(), std::numeric_limits<UInt64>::max() );
        LUMEN_CHECK_EQ( MinInt64.Length(), std::numeric_limits<Int64>::max() );

        /** Just below the boundary the Float64-rounded length still converts back exactly. */
        const Maths::TVec<Int64, 3> BelowBoundary( Int64{ 1000000000000LL }, 0, 0 );
        LUMEN_CHECK_EQ( BelowBoundary.Length(), Int64{ 1000000000000LL } );
    }

    LUMEN_TEST( Vec_Ints, LengthSaturatesAboveTypeMaximum )
    {
        /** sqrt(2) * INT32_MAX exceeds Int32: Length saturates to the type maximum instead of overflowing. */
        LUMEN_CHECK_EQ( Maths::FVec3i( std::numeric_limits<Int32>::max(), std::numeric_limits<Int32>::max(), 0 ).Length(),
                        std::numeric_limits<Int32>::max() );
        LUMEN_CHECK_EQ( Maths::FVec3u( std::numeric_limits<UInt32>::max(), std::numeric_limits<UInt32>::max(), 0 ).Length(),
                        std::numeric_limits<UInt32>::max() );
        LUMEN_CHECK_EQ( Maths::FVec3u( 3000000000U, 4000000000U, 0 ).Length(), std::numeric_limits<UInt32>::max() );
        LUMEN_CHECK_EQ( Maths::FVec3u( 0U, 0U, 7U ).Length(), 7U );
    }

    LUMEN_TEST( Vec_Ints, NormalizeLargeComponents )
    {
        /** Axis-aligned large vectors normalise exactly through the widened Length. */
        LUMEN_CHECK_TRUE( Maths::FVec3i( 1000000000, 0, 0 ).Normalize() == Maths::FVec3i( 1, 0, 0 ) );
        LUMEN_CHECK_TRUE( Maths::FVec3i( std::numeric_limits<Int32>::max(), 0, 0 ).Normalize() == Maths::FVec3i( 1, 0, 0 ) );
        LUMEN_CHECK_TRUE( Maths::FVec3u( 4000000000U, 0, 0 ).Normalize() == Maths::FVec3u( 1U, 0, 0 ) );

        /** Documented integral truncation: every component is smaller than the length, so
         *  component-wise integer division by Length yields the zero vector. */
        LUMEN_CHECK_TRUE( Maths::FVec3i( 600000000, 800000000, 0 ).Normalize() == Maths::FVec3i( 0, 0, 0 ) );

        const Maths::FVec3i Fallback( 0, 0, 1 );
        LUMEN_CHECK_TRUE( Maths::FVec3i( 0, 0, 0 ).NormalizeOr( Fallback ) == Fallback );
    }

    LUMEN_TEST( Vec_IntsNormalizeOr, LargeComponentsDoNotOverflowLengthSquared )
    {
        /** Regression: NormalizeOr used to route through LengthSquared, whose Int32 dot product
         *  overflows (UB) for 1e9-scale components. Old result: undefined / fallback-or-garbage.
         *  The fix decides on the widened Length instead. */
        const Maths::FVec3i Fallback( 0, 0, 1 );
        LUMEN_CHECK_TRUE( Maths::FVec3i( 1000000000, 0, 0 ).NormalizeOr( Fallback ) == Maths::FVec3i( 1, 0, 0 ) );
        LUMEN_CHECK_TRUE( Maths::FVec3i( -1000000000, 0, 0 ).NormalizeOr( Fallback ) == Maths::FVec3i( -1, 0, 0 ) );
    }

    LUMEN_TEST( Vec_NormalizePlane, IntegralPlaneDividesDirectly )
    {
        /** Regression: reciprocal-then-truncate computed 1/5 == 0 and zeroed the whole plane.
         *  Old result: (0, 0, 0, 0). Direct division keeps (0, 0, 1, 2). */
        LUMEN_CHECK_TRUE( Maths::NormalizePlane( Maths::FVec4i( 0, 0, 5, 10 ) ) == Maths::FVec4i( 0, 0, 1, 2 ) );
        LUMEN_CHECK_TRUE( Maths::NormalizePlane( Maths::FVec4i( 0, 0, -5, 10 ) ) == Maths::FVec4i( 0, 0, -1, 2 ) );

        /** Zero normal leaves an integral plane unchanged, like the floating-point policy. */
        LUMEN_CHECK_TRUE( Maths::NormalizePlane( Maths::FVec4i( 0, 0, 0, 10 ) ) == Maths::FVec4i( 0, 0, 0, 10 ) );
    }

    LUMEN_TEST( Vec_Ints, ScalarAndComponentDivisionTruncate )
    {
        LUMEN_CHECK_TRUE( ( Maths::FVec3i( 7, 8, 9 ) / 2 ) == Maths::FVec3i( 3, 4, 4 ) );
        LUMEN_CHECK_TRUE( ( Maths::FVec3i( -7, 8, -9 ) / 2 ) == Maths::FVec3i( -3, 4, -4 ) );
        LUMEN_CHECK_TRUE( ( 100 / Maths::FVec3i( 3, 4, 6 ) ) == Maths::FVec3i( 33, 25, 16 ) );
        LUMEN_CHECK_TRUE( ( Maths::FVec3u( 7U, 8U, 9U ) / 2U ) == Maths::FVec3u( 3U, 4U, 4U ) );
        LUMEN_CHECK_TRUE( ( Maths::FVec3i( 7, 8, 9 ) / Maths::FVec3i( 2, 3, 4 ) ) == Maths::FVec3i( 3, 2, 2 ) );
        LUMEN_CHECK_TRUE( ( 2 * Maths::FVec3i( 3, -4, 5 ) ) == Maths::FVec3i( 6, -8, 10 ) );
    }

    /** Cross is dim-3 only; probed through a dependent concept (a non-dependent
     *  requires-expression is a hard error instead of false). */
    template <typename VecType>
    concept CHasCross = requires( VecType Left, VecType Right ) { Left.Cross( Right ); };

    /* */

    LUMEN_TEST( Vec_Ctor, CrossExistsOnlyForDimensionThree )
    {
        static_assert( CHasCross<Maths::FVec3f> );
        static_assert( not CHasCross<Maths::FVec2f> );
        static_assert( not CHasCross<Maths::FVec4f> );
        static_assert( not CHasCross<Maths::TVec<Float32, 1>> );

        LUMEN_CHECK_TRUE( Maths::FVec3f( 1.0F, 0.0F, 0.0F ).Cross( Maths::FVec3f( 0.0F, 1.0F, 0.0F ) ) ==
                          Maths::FVec3f( 0.0F, 0.0F, 1.0F ) );
    }

    LUMEN_TEST( Vec_Ctor, BroadcastConstructorIsExplicit )
    {
        /** The all-components scalar ctor is explicit: direct-initialisation works,
         *  implicit scalar-to-vector conversion does not compile. */
        static_assert( !std::is_convertible_v<Float32, Maths::FVec3f> );
        static_assert( std::is_constructible_v<Maths::FVec3f, Float32> );
        static_assert( !std::is_convertible_v<Float64, Maths::FVec3d> );

        const Maths::FVec3f Broadcast( Float32{ 4 } );
        LUMEN_CHECK_TRUE( Broadcast == Maths::FVec3f( 4.0F, 4.0F, 4.0F ) );
    }

} // namespace

} // namespace Lumen
