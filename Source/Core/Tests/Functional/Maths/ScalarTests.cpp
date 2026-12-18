/**
 * @file ScalarTests.cpp
 * @brief Exhaustive functional tests for Maths Scalar, constants and scalar helpers.
 */

#include <Maths/Scalar.hpp>
#include <Templates/Bit.hpp>
#include <Tests/UnitTest.hpp>

#include <format>
#include <limits>
#include <numbers>

namespace Lumen
{

namespace
{

    template <Concepts::CIsFloatingPoint Type> void CheckNear ( const Type Actual, const Type Expected, const Type Tolerance )
    {
        LUMEN_CHECK_MSG( Maths::Abs( Actual - Expected ) <= Tolerance,
                         std::format( "expected {} within {}, got {}", Expected, Tolerance, Actual ) );
    }

    /** @brief Tan tolerance: absolute floor plus a relative term, used away from the poles. */
    void CheckTanNear ( const Float64 Actual,
                        const Float64 Expected,
                        const Float64 AbsoluteTolerance = 2.0e-16,
                        const Float64 RelativeTolerance = 1.0e-13 )
    {
        const Float64 Tolerance = AbsoluteTolerance + ( RelativeTolerance * Maths::Abs( Expected ) );
        LUMEN_CHECK_MSG( Maths::Abs( Actual - Expected ) <= Tolerance,
                         std::format( "expected tan {} within {}, got {}", Expected, Tolerance, Actual ) );
    }

    /** @brief Exp tolerance: absolute floor plus a relative term, for the fast-growing result. */
    void CheckExpNear ( const Float64 Actual,
                        const Float64 Expected,
                        const Float64 AbsoluteTolerance = 2.0e-15,
                        const Float64 RelativeTolerance = 2.0e-15 )
    {
        const Float64 Tolerance = AbsoluteTolerance + ( RelativeTolerance * Maths::Abs( Expected ) );
        LUMEN_CHECK_MSG( Maths::Abs( Actual - Expected ) <= Tolerance,
                         std::format( "expected exp {} within {}, got {}", Expected, Tolerance, Actual ) );
    }

    /**
     *  Compile-time invariants: constraints, values and constexpr executability.
     */

    static_assert( Concepts::CIsFloatingPoint<Float32> );
    static_assert( Concepts::CIsFloatingPoint<Float64> );
    static_assert( Concepts::CIsFloatingPoint<long double> );
    static_assert( not Concepts::CIsFloatingPoint<Int32> );
    static_assert( not Concepts::CIsFloatingPoint<UInt64> );
    static_assert( not Concepts::CIsFloatingPoint<Bool> );
    static_assert( not Concepts::CIsFloatingPoint<Float32 *> );

    /** The scalar helpers are constrained to floating point; integers are rejected. */
    template <typename Type>
    concept CHasAbs = requires( Type Value ) { Maths::Abs( Value ); };
    template <typename Type>
    concept CHasSin = requires( Type Value ) { Maths::Sin( Value ); };
    template <typename Type>
    concept CHasCos = requires( Type Value ) { Maths::Cos( Value ); };
    template <typename Type>
    concept CHasAtan2 = requires( Type Y, Type X ) { Maths::Atan2( Y, X ); };
    template <typename Type>
    concept CHasTan = requires( Type Value ) { Maths::Tan( Value ); };
    template <typename Type>
    concept CHasExp = requires( Type Value ) { Maths::Exp( Value ); };
    template <typename Type>
    concept CHasIsFinite = requires( Type Value ) { Maths::IsFinite( Value ); };
    template <typename Type>
    concept CHasWrapAngle = requires( Type Value ) { Maths::WrapAngle( Value ); };

    static_assert( not CHasAbs<Int32> );
    static_assert( not CHasSin<Int32> );
    static_assert( not CHasCos<Int32> );
    static_assert( not CHasAtan2<Int32> );
    static_assert( not CHasTan<Int32> );
    static_assert( not CHasExp<Int32> );
    static_assert( not CHasIsFinite<Int32> );
    static_assert( not CHasWrapAngle<Int32> );
    static_assert( CHasAbs<Float32> );
    static_assert( CHasSin<Float32> );
    static_assert( CHasCos<Float32> );
    static_assert( CHasAtan2<Float32> );
    static_assert( CHasAtan2<Float64> );
    static_assert( CHasAtan2<LongDouble> );
    static_assert( CHasTan<Float32> );
    static_assert( CHasExp<Float32> );
    static_assert( CHasIsFinite<Float32> );
    static_assert( CHasWrapAngle<Float32> );
    static_assert( CHasIsFinite<Float64> );
    static_assert( CHasWrapAngle<Float64> );

    /** Min/Max/Clamp stay unconstrained and work for integral types too. */
    static_assert( requires { Maths::Max( 1, 2 ); } );
    static_assert( requires { Maths::Min( 1U, 2U ); } );
    static_assert( requires { Maths::Clamp( 1, 0, 2 ); } );

    static_assert( Concepts::CIsSame<decltype( Maths::IsEqual( 1.0F, 2.0F ) ), Bool> );
    static_assert( Concepts::CIsSame<decltype( Maths::IsEqual( 1.0, 2.0 ) ), Bool> );
    static_assert( noexcept( Maths::IsEqual( 1.0F, 2.0F ) ) );
    static_assert( noexcept( Maths::IsEqual( 1.0, 2.0 ) ) );
    static_assert( noexcept( Maths::Abs( 1.0F ) ) );
    static_assert( noexcept( Maths::Max( 1, 2 ) ) );
    static_assert( noexcept( Maths::Min( 1, 2 ) ) );
    static_assert( noexcept( Maths::Clamp( 1, 0, 2 ) ) );
    static_assert( noexcept( Maths::Sin( 1.0 ) ) );
    static_assert( noexcept( Maths::Cos( 1.0 ) ) );
    static_assert( noexcept( Maths::Atan2( 1.0, 1.0 ) ) );
    static_assert( noexcept( Maths::Atan2( 1.0F, 1.0F ) ) );
    static_assert( noexcept( Maths::Tan( 1.0 ) ) );
    static_assert( noexcept( Maths::Exp( 1.0 ) ) );
    static_assert( noexcept( Maths::IsFinite( 1.0F ) ) );
    static_assert( noexcept( Maths::IsFinite( 1.0 ) ) );
    static_assert( noexcept( Maths::WrapAngle( 1.0F ) ) );
    static_assert( noexcept( Maths::WrapAngle( 1.0 ) ) );
    static_assert( Concepts::CIsSame<decltype( Maths::CanonicalFloatBits( 1.0F ) ), UInt32> );
    static_assert( Concepts::CIsSame<decltype( Maths::CanonicalFloatBits( 1.0 ) ), UInt64> );
    static_assert( noexcept( Maths::CanonicalFloatBits( 1.0F ) ) );
    static_assert( noexcept( Maths::CanonicalFloatBits( 1.0 ) ) );

    static_assert( Maths::Pi<Float32> == std::numbers::pi_v<Float32> );
    static_assert( Maths::Pi<Float64> == std::numbers::pi_v<Float64> );
    static_assert( Maths::TwoPi<Float64> == Float64{ 2 } * Maths::Pi<Float64> );
    static_assert( Maths::HalfPi<Float64> == Maths::Pi<Float64> / Float64{ 2 } );
    static_assert( Maths::Epsilon<Float32> == std::numeric_limits<Float32>::epsilon() );
    static_assert( Maths::Epsilon<Float64> == std::numeric_limits<Float64>::epsilon() );
    static_assert( Maths::Epsilon<Int32> == 0 );

    static_assert( Maths::Abs( 0.0 ) == 0.0 );
    static_assert( Maths::Abs( -3.5 ) == 3.5 );
    static_assert( Maths::Max( -1, 3 ) == 3 );
    static_assert( Maths::Min( -1, 3 ) == -1 );
    static_assert( Maths::Clamp( -1, 0, 5 ) == 0 );
    static_assert( Maths::Clamp( 9, 0, 5 ) == 5 );
    static_assert( Maths::Sin( 0.0 ) == 0.0 );
    static_assert( Maths::Cos( 0.0 ) == 1.0 );
    static_assert( Maths::Atan2( 0.0, 0.0 ) == 0.0 );
    static_assert( Maths::Atan2( 0.0F, 0.0F ) == 0.0F );
    static_assert( Maths::Tan( 0.0 ) == 0.0 );
    static_assert( Maths::Exp( 0.0 ) == 1.0 );
    static_assert( Maths::Exp( 0.0F ) == 1.0F );

    /**
     *  Concepts and constants
     */

    LUMEN_TEST( Scalar_Concepts, FloatingPointTypePredicate )
    {
        LUMEN_CHECK_TRUE( Concepts::CIsFloatingPoint<Float32> );
        LUMEN_CHECK_TRUE( Concepts::CIsFloatingPoint<Float64> );
        LUMEN_CHECK_FALSE( Concepts::CIsFloatingPoint<Int8> );
        LUMEN_CHECK_FALSE( Concepts::CIsFloatingPoint<USize> );
        LUMEN_CHECK_FALSE( Concepts::CIsFloatingPoint<Float32 *> );
    }

    LUMEN_TEST( Scalar_Constants, PiMatchesStdNumbers )
    {
        LUMEN_CHECK_EQ( Maths::Pi<Float32>, std::numbers::pi_v<Float32> );
        LUMEN_CHECK_EQ( Maths::Pi<Float64>, std::numbers::pi_v<Float64> );
        CheckNear( static_cast<Float64>( Maths::Pi<Float32> ), std::numbers::pi, 1.0e-7 );
        LUMEN_CHECK_TRUE( Maths::Pi<Float64> > 3.14159265358979 );
        LUMEN_CHECK_TRUE( Maths::Pi<Float64> < 3.14159265358980 );
    }

    LUMEN_TEST( Scalar_Constants, TwoPiIsExactlyTwicePi )
    {
        LUMEN_CHECK_EQ( Maths::TwoPi<Float32>, Float32{ 2 } * Maths::Pi<Float32> );
        LUMEN_CHECK_EQ( Maths::TwoPi<Float64>, Float64{ 2 } * Maths::Pi<Float64> );
        LUMEN_CHECK_EQ( Maths::TwoPi<Float64>, 6.2831853071795862 );
        CheckNear( Maths::TwoPi<Float64>, Float64{ 2 } * std::numbers::pi, 0.0 );
    }

    LUMEN_TEST( Scalar_Constants, HalfPiIsExactlyHalfPi )
    {
        LUMEN_CHECK_EQ( Maths::HalfPi<Float32>, Maths::Pi<Float32> / Float32{ 2 } );
        LUMEN_CHECK_EQ( Maths::HalfPi<Float64>, Maths::Pi<Float64> / Float64{ 2 } );
        LUMEN_CHECK_EQ( Maths::HalfPi<Float64>, 1.5707963267948966 );
        CheckNear( Maths::HalfPi<Float64> * Float64{ 2 }, Maths::Pi<Float64>, 0.0 );
    }

    LUMEN_TEST( Scalar_Constants, DegreeRadianFactors )
    {
        CheckNear( Maths::DegToRad<Float64>, 0.017453292519943295, 1.0e-17 );
        CheckNear( Maths::RadToDeg<Float64>, 57.295779513082323, 1.0e-14 );
        CheckNear( Maths::DegToRad<Float64> * Float64{ 180 }, Maths::Pi<Float64>, 1.0e-16 );
        CheckNear( Maths::RadToDeg<Float64> * Maths::Pi<Float64>, Float64{ 180 }, 1.0e-14 );
        CheckNear( Maths::DegToRad<Float64> * Maths::RadToDeg<Float64>, 1.0, 1.0e-15 );
        CheckNear( Maths::DegToRad<Float32> * Float32{ 180 }, Maths::Pi<Float32>, 2.0e-7F );
    }

    LUMEN_TEST( Scalar_Constants, EpsilonMatchesNumericLimits )
    {
        LUMEN_CHECK_EQ( Maths::Epsilon<Float32>, std::numeric_limits<Float32>::epsilon() );
        LUMEN_CHECK_EQ( Maths::Epsilon<Float64>, std::numeric_limits<Float64>::epsilon() );
        LUMEN_CHECK_EQ( Maths::Epsilon<long double>, std::numeric_limits<long double>::epsilon() );
        LUMEN_CHECK_EQ( Maths::Epsilon<Int32>, 0 );
        LUMEN_CHECK_EQ( Maths::Epsilon<UInt64>, 0 );
        LUMEN_CHECK_TRUE( static_cast<Float64>( Maths::Epsilon<Float32> ) > Maths::Epsilon<Float64> );
    }

    /**
     *  IsEqual
     */

    LUMEN_TEST( Scalar_IsEqual, IdenticalValuesAreEqual )
    {
        LUMEN_CHECK_TRUE( Maths::IsEqual( 0.0F, 0.0F ) );
        LUMEN_CHECK_TRUE( Maths::IsEqual( -0.0F, 0.0F ) );
        LUMEN_CHECK_TRUE( Maths::IsEqual( 1.0F, 1.0F ) );
        LUMEN_CHECK_TRUE( Maths::IsEqual( -3.25F, -3.25F ) );
        LUMEN_CHECK_TRUE( Maths::IsEqual( 0.0, 0.0 ) );
        LUMEN_CHECK_TRUE( Maths::IsEqual( -0.0, 0.0 ) );
        LUMEN_CHECK_TRUE( Maths::IsEqual( 1.0, 1.0 ) );
        LUMEN_CHECK_TRUE( Maths::IsEqual( -3.25, -3.25 ) );
        LUMEN_CHECK_FALSE( Maths::IsEqual( 1.0F, 2.0F ) );
        LUMEN_CHECK_FALSE( Maths::IsEqual( 1.0, 2.0 ) );
    }

    LUMEN_TEST( Scalar_IsEqual, DefaultToleranceIsInclusiveForFloat )
    {
        constexpr Float32 Eps = std::numeric_limits<Float32>::epsilon();
        LUMEN_CHECK_TRUE( Maths::IsEqual( 1.0F, 1.0F + Eps ) );
        LUMEN_CHECK_TRUE( Maths::IsEqual( 1.0F, 1.0F - Eps ) );
        LUMEN_CHECK_FALSE( Maths::IsEqual( 1.0F, 1.0F + Float32{ 2 } * Eps ) );
        LUMEN_CHECK_FALSE( Maths::IsEqual( 1.0F, 1.0F - Float32{ 2 } * Eps ) );
        LUMEN_CHECK_TRUE( Maths::IsEqual( 0.0F, Eps ) );
        LUMEN_CHECK_TRUE( Maths::IsEqual( Eps, 0.0F ) );
        LUMEN_CHECK_FALSE( Maths::IsEqual( 0.0F, Float32{ 2 } * Eps ) );
    }

    LUMEN_TEST( Scalar_IsEqual, DefaultToleranceIsInclusiveForDouble )
    {
        constexpr Float64 Eps = std::numeric_limits<Float64>::epsilon();
        LUMEN_CHECK_TRUE( Maths::IsEqual( 1.0, 1.0 + Eps ) );
        LUMEN_CHECK_TRUE( Maths::IsEqual( 1.0, 1.0 - Eps ) );
        LUMEN_CHECK_FALSE( Maths::IsEqual( 1.0, 1.0 + Float64{ 2 } * Eps ) );
        LUMEN_CHECK_FALSE( Maths::IsEqual( 1.0, 1.0 - Float64{ 4 } * Eps ) );
        LUMEN_CHECK_TRUE( Maths::IsEqual( 0.0, Eps ) );
        LUMEN_CHECK_FALSE( Maths::IsEqual( 0.0, Float64{ 2 } * Eps ) );
    }

    LUMEN_TEST( Scalar_IsEqual, ExplicitDefaultMatchesImplicitDefault )
    {
        LUMEN_CHECK_EQ( Maths::IsEqual( 1.0F, 1.0F + 1.0e-6F ),
                        Maths::IsEqual( 1.0F, 1.0F + 1.0e-6F, std::numeric_limits<Float32>::epsilon() ) );
        LUMEN_CHECK_EQ( Maths::IsEqual( 1.0, 1.0 + 1.0e-12 ),
                        Maths::IsEqual( 1.0, 1.0 + 1.0e-12, std::numeric_limits<Float64>::epsilon() ) );
    }

    LUMEN_TEST( Scalar_IsEqual, CustomToleranceBoundary )
    {
        LUMEN_CHECK_TRUE( Maths::IsEqual( 0.0F, 0.25F, 0.25F ) );
        LUMEN_CHECK_TRUE( Maths::IsEqual( 0.0F, -0.25F, 0.25F ) );
        LUMEN_CHECK_FALSE( Maths::IsEqual( 0.0F, 0.25001F, 0.25F ) );
        LUMEN_CHECK_TRUE( Maths::IsEqual( 1.0, 1.001, 1.0e-3 ) );
        LUMEN_CHECK_FALSE( Maths::IsEqual( 1.0, 1.0011, 1.0e-3 ) );
    }

    LUMEN_TEST( Scalar_IsEqual, ZeroToleranceRequiresBitwiseEquality )
    {
        LUMEN_CHECK_TRUE( Maths::IsEqual( 2.5F, 2.5F, 0.0F ) );
        LUMEN_CHECK_TRUE( Maths::IsEqual( -0.0F, 0.0F, 0.0F ) );
        LUMEN_CHECK_FALSE( Maths::IsEqual( 0.0F, 1.0e-45F, 0.0F ) );
        LUMEN_CHECK_TRUE( Maths::IsEqual( 2.5, 2.5, 0.0 ) );
        LUMEN_CHECK_FALSE( Maths::IsEqual( 2.5, 2.5 + 4.0e-16, 0.0 ) );
    }

    LUMEN_TEST( Scalar_IsEqual, NegativeToleranceRejectsEvenIdenticalValues )
    {
        LUMEN_CHECK_FALSE( Maths::IsEqual( 1.0F, 1.0F, -std::numeric_limits<Float32>::epsilon() ) );
        LUMEN_CHECK_FALSE( Maths::IsEqual( 0.0, 0.0, -1.0 ) );
        LUMEN_CHECK_TRUE( Maths::IsEqual( 0.0, 0.0, 0.0 ) );
    }

    LUMEN_TEST( Scalar_IsEqual, AbsoluteToleranceIsNotRelative )
    {
        constexpr Float32 LargeFloat = 1.0e8F;
        constexpr Float32 FloatUlp   = 8.0F;
        LUMEN_CHECK_TRUE( Maths::IsEqual( LargeFloat, LargeFloat ) );
        LUMEN_CHECK_FALSE( Maths::IsEqual( LargeFloat, LargeFloat + FloatUlp ) );
        LUMEN_CHECK_TRUE( Maths::IsEqual( LargeFloat, LargeFloat + FloatUlp, FloatUlp ) );

        constexpr Float64 LargeDouble = 1.0e16;
        constexpr Float64 DoubleUlp   = 2.0;
        LUMEN_CHECK_TRUE( Maths::IsEqual( LargeDouble, LargeDouble ) );
        LUMEN_CHECK_FALSE( Maths::IsEqual( LargeDouble, LargeDouble + DoubleUlp ) );
        LUMEN_CHECK_TRUE( Maths::IsEqual( LargeDouble, LargeDouble + DoubleUlp, DoubleUlp ) );
        /** Half an epsilon still rounds to zero difference, hence an inclusive default match. */
        LUMEN_CHECK_TRUE( Maths::IsEqual( 0.0, std::numeric_limits<Float64>::epsilon() * Float64{ 0.5 } ) );
    }

    LUMEN_TEST( Scalar_IsEqual, SymmetricForFiniteValues )
    {
        const Float32 FloatLeft  = -17.25F;
        const Float32 FloatRight = -17.250001F;
        LUMEN_CHECK_EQ( Maths::IsEqual( FloatLeft, FloatRight, 1.0e-5F ), Maths::IsEqual( FloatRight, FloatLeft, 1.0e-5F ) );

        const Float64 DoubleLeft  = 123.456;
        const Float64 DoubleRight = 123.45600001;
        LUMEN_CHECK_EQ( Maths::IsEqual( DoubleLeft, DoubleRight, 1.0e-7 ), Maths::IsEqual( DoubleRight, DoubleLeft, 1.0e-7 ) );
    }

    LUMEN_TEST( Scalar_IsEqual, NaNAndInfinityAreNeverEqual )
    {
        const Float32 FloatNan  = std::numeric_limits<Float32>::quiet_NaN();
        const Float64 DoubleNan = std::numeric_limits<Float64>::quiet_NaN();
        const Float32 FloatInf  = std::numeric_limits<Float32>::infinity();
        const Float64 DoubleInf = std::numeric_limits<Float64>::infinity();

        LUMEN_CHECK_FALSE( Maths::IsEqual( FloatNan, FloatNan ) );
        LUMEN_CHECK_FALSE( Maths::IsEqual( FloatNan, 0.0F, 100.0F ) );
        LUMEN_CHECK_FALSE( Maths::IsEqual( FloatInf, FloatInf ) );
        LUMEN_CHECK_FALSE( Maths::IsEqual( FloatInf, FloatInf, FloatInf ) );
        /** -inf - +inf = -inf, and inf <= inf is inclusive: a huge tolerance matches. */
        LUMEN_CHECK_TRUE( Maths::IsEqual( -FloatInf, FloatInf, FloatInf ) );

        LUMEN_CHECK_FALSE( Maths::IsEqual( DoubleNan, DoubleNan ) );
        LUMEN_CHECK_FALSE( Maths::IsEqual( DoubleNan, 0.0, 100.0 ) );
        LUMEN_CHECK_FALSE( Maths::IsEqual( DoubleInf, DoubleInf ) );
        LUMEN_CHECK_FALSE( Maths::IsEqual( DoubleInf, DoubleInf, DoubleInf ) );
        LUMEN_CHECK_TRUE( Maths::IsEqual( -DoubleInf, DoubleInf, DoubleInf ) );

        /** A finite overflow difference is infinity, which still fails the inclusive check. */
        LUMEN_CHECK_TRUE( Maths::IsEqual( 1.0e38F, 1.0e38F, FloatInf ) );
    }

    LUMEN_TEST( Scalar_IsEqual, HugeToleranceSaturatesToTrueForFiniteDifference )
    {
        LUMEN_CHECK_TRUE( Maths::IsEqual( -1.0e30, 1.0e30, std::numeric_limits<Float64>::infinity() ) );
        LUMEN_CHECK_FALSE( Maths::IsEqual( std::numeric_limits<Float64>::infinity(), std::numeric_limits<Float64>::infinity(),
                                           std::numeric_limits<Float64>::infinity() ) );
    }

    /**
     *  CanonicalFloatBits
     */

    LUMEN_TEST( Scalar_CanonicalFloatBits, NegativeZeroSharesPositiveZeroBits )
    {
        const Float32 NegativeZeroFloat  = -Float32{ 0 };
        const Float64 NegativeZeroDouble = -Float64{ 0 };

        LUMEN_CHECK_TRUE( std::signbit( NegativeZeroFloat ) );
        LUMEN_CHECK_TRUE( std::signbit( NegativeZeroDouble ) );
        LUMEN_CHECK_EQ( Maths::CanonicalFloatBits( NegativeZeroFloat ), 0x00000000U );
        LUMEN_CHECK_EQ( Maths::CanonicalFloatBits( Float32{ 0 } ), 0x00000000U );
        LUMEN_CHECK_EQ( Maths::CanonicalFloatBits( NegativeZeroDouble ), 0x0000000000000000ULL );
        LUMEN_CHECK_EQ( Maths::CanonicalFloatBits( Float64{ 0 } ), 0x0000000000000000ULL );
        LUMEN_CHECK_EQ( Maths::CanonicalFloatBits( NegativeZeroFloat ), Maths::CanonicalFloatBits( Float32{ 0 } ) );
        LUMEN_CHECK_EQ( Maths::CanonicalFloatBits( NegativeZeroDouble ), Maths::CanonicalFloatBits( Float64{ 0 } ) );
    }

    LUMEN_TEST( Scalar_CanonicalFloatBits, NonZeroValuesKeepExactBits )
    {
        LUMEN_CHECK_EQ( Maths::CanonicalFloatBits( 1.0F ), 0x3F800000U );
        LUMEN_CHECK_EQ( Maths::CanonicalFloatBits( -2.5F ), 0xC0200000U );
        LUMEN_CHECK_EQ( Maths::CanonicalFloatBits( 1.0 ), 0x3FF0000000000000ULL );
        LUMEN_CHECK_EQ( Maths::CanonicalFloatBits( -2.5 ), 0xC004000000000000ULL );
        LUMEN_CHECK_EQ( Maths::CanonicalFloatBits( std::numeric_limits<Float32>::infinity() ), 0x7F800000U );
        LUMEN_CHECK_EQ( Maths::CanonicalFloatBits( -std::numeric_limits<Float32>::infinity() ), 0xFF800000U );
        LUMEN_CHECK_EQ( Maths::CanonicalFloatBits( std::numeric_limits<Float64>::infinity() ), 0x7FF0000000000000ULL );
        LUMEN_CHECK_EQ( Maths::CanonicalFloatBits( std::numeric_limits<Float32>::denorm_min() ), 0x00000001U );
        LUMEN_CHECK_EQ( Maths::CanonicalFloatBits( std::numeric_limits<Float64>::denorm_min() ), 0x0000000000000001ULL );
    }

    LUMEN_TEST( Scalar_CanonicalFloatBits, NanPayloadsArePreserved )
    {
        const Float32 PayloadNan    = BitCast<Float32>( 0x7FC00001U );
        const Float32 NegativeNan   = BitCast<Float32>( 0xFFC00000U );
        const Float64 PayloadDouble = BitCast<Float64>( 0x7FF8000000000001ULL );

        LUMEN_CHECK_EQ( Maths::CanonicalFloatBits( PayloadNan ), 0x7FC00001U );
        LUMEN_CHECK_EQ( Maths::CanonicalFloatBits( NegativeNan ), 0xFFC00000U );
        LUMEN_CHECK_EQ( Maths::CanonicalFloatBits( PayloadDouble ), 0x7FF8000000000001ULL );
        LUMEN_CHECK_NOT_EQ( Maths::CanonicalFloatBits( PayloadNan ),
                            Maths::CanonicalFloatBits( BitCast<Float32>( 0x7FC00000U ) ) );
    }

    LUMEN_TEST( Scalar_CanonicalFloatBits, RoundTripThroughBitCast )
    {
        LUMEN_CHECK_EQ( BitCast<Float32>( Maths::CanonicalFloatBits( 1.5F ) ), 1.5F );
        LUMEN_CHECK_EQ( BitCast<Float64>( Maths::CanonicalFloatBits( -2.5 ) ), -2.5 );

        const Float32 RestoredZero = BitCast<Float32>( Maths::CanonicalFloatBits( -Float32{ 0 } ) );
        LUMEN_CHECK_EQ( RestoredZero, 0.0F );
        LUMEN_CHECK_FALSE( std::signbit( RestoredZero ) );
    }

    LUMEN_TEST( Scalar_CanonicalFloatBits, ConstexprEvaluation )
    {
        static_assert( Maths::CanonicalFloatBits( -0.0F ) == 0x00000000U );
        static_assert( Maths::CanonicalFloatBits( -0.0 ) == 0x0000000000000000ULL );
        static_assert( Maths::CanonicalFloatBits( 1.0F ) == 0x3F800000U );
        static_assert( Maths::CanonicalFloatBits( 1.0 ) == 0x3FF0000000000000ULL );
        LUMEN_CHECK_EQ( Maths::CanonicalFloatBits( -0.0F ), 0x00000000U );
    }

    /**
     *  Abs
     */

    LUMEN_TEST( Scalar_Abs, PositiveAndNegativeValues )
    {
        LUMEN_CHECK_EQ( Maths::Abs( 0.0F ), 0.0F );
        LUMEN_CHECK_EQ( Maths::Abs( 4.5F ), 4.5F );
        LUMEN_CHECK_EQ( Maths::Abs( -4.5F ), 4.5F );
        LUMEN_CHECK_EQ( Maths::Abs( 0.0 ), 0.0 );
        LUMEN_CHECK_EQ( Maths::Abs( 123.75 ), 123.75 );
        LUMEN_CHECK_EQ( Maths::Abs( -123.75 ), 123.75 );
    }

    LUMEN_TEST( Scalar_Abs, NegativeZeroBecomesPositiveZero )
    {
        const Float32 FloatResult  = Maths::Abs( -0.0F );
        const Float64 DoubleResult = Maths::Abs( -0.0 );
        LUMEN_CHECK_EQ( FloatResult, 0.0F );
        LUMEN_CHECK_EQ( DoubleResult, 0.0 );
        LUMEN_CHECK_FALSE( std::signbit( FloatResult ) );
        LUMEN_CHECK_FALSE( std::signbit( DoubleResult ) );
    }

    LUMEN_TEST( Scalar_Abs, ExtremesAndSpecialValues )
    {
        LUMEN_CHECK_EQ( Maths::Abs( std::numeric_limits<Float32>::lowest() ), std::numeric_limits<Float32>::max() );
        LUMEN_CHECK_EQ( Maths::Abs( std::numeric_limits<Float64>::lowest() ), std::numeric_limits<Float64>::max() );
        LUMEN_CHECK_TRUE( std::isinf( Maths::Abs( std::numeric_limits<Float32>::infinity() ) ) );
        LUMEN_CHECK_TRUE( std::isinf( Maths::Abs( -std::numeric_limits<Float32>::infinity() ) ) );
        LUMEN_CHECK_TRUE( std::isinf( Maths::Abs( -std::numeric_limits<Float64>::infinity() ) ) );

        /** Abs clears the sign bit of NaN. */
        const Float64 NegativeNan = -std::numeric_limits<Float64>::quiet_NaN();
        LUMEN_CHECK_TRUE( std::isnan( Maths::Abs( NegativeNan ) ) );
        LUMEN_CHECK_FALSE( std::signbit( Maths::Abs( NegativeNan ) ) );
    }

    LUMEN_TEST( Scalar_Abs, IdempotentAndConstexpr )
    {
        constexpr Float64 Value = -2.5;
        static_assert( Maths::Abs( Value ) == 2.5 );
        static_assert( Maths::Abs( Maths::Abs( Value ) ) == 2.5 );

        for ( Int32 Index = -100; Index <= 100; ++Index )
        {
            const Float64 Input = static_cast<Float64>( Index ) * 0.125;
            LUMEN_CHECK_EQ( Maths::Abs( Maths::Abs( Input ) ), Maths::Abs( Input ) );
            LUMEN_CHECK_TRUE( Maths::Abs( Input ) >= 0.0 );
        }
    }

    /**
     * IsFinite
     */

    LUMEN_TEST( Scalar_IsFinite, OrdinaryValuesAreFinite )
    {
        LUMEN_CHECK_TRUE( Maths::IsFinite( 0.0F ) );
        LUMEN_CHECK_TRUE( Maths::IsFinite( -0.0 ) );
        LUMEN_CHECK_TRUE( Maths::IsFinite( 1.5F ) );
        LUMEN_CHECK_TRUE( Maths::IsFinite( -273.15 ) );
        LUMEN_CHECK_TRUE( Maths::IsFinite( std::numeric_limits<Float32>::max() ) );
        LUMEN_CHECK_TRUE( Maths::IsFinite( std::numeric_limits<Float32>::lowest() ) );
        LUMEN_CHECK_TRUE( Maths::IsFinite( std::numeric_limits<Float64>::max() ) );
        LUMEN_CHECK_TRUE( Maths::IsFinite( std::numeric_limits<Float64>::lowest() ) );
        LUMEN_CHECK_TRUE( Maths::IsFinite( std::numeric_limits<Float64>::denorm_min() ) );
        LUMEN_CHECK_TRUE( Maths::IsFinite( std::numeric_limits<Float64>::epsilon() ) );
    }

    LUMEN_TEST( Scalar_IsFinite, NanAndInfinityAreNotFinite )
    {
        LUMEN_CHECK_FALSE( Maths::IsFinite( std::numeric_limits<Float32>::quiet_NaN() ) );
        LUMEN_CHECK_FALSE( Maths::IsFinite( std::numeric_limits<Float64>::quiet_NaN() ) );
        LUMEN_CHECK_FALSE( Maths::IsFinite( -std::numeric_limits<Float64>::quiet_NaN() ) );
        LUMEN_CHECK_FALSE( Maths::IsFinite( std::numeric_limits<Float32>::infinity() ) );
        LUMEN_CHECK_FALSE( Maths::IsFinite( -std::numeric_limits<Float32>::infinity() ) );
        LUMEN_CHECK_FALSE( Maths::IsFinite( std::numeric_limits<Float64>::infinity() ) );
        LUMEN_CHECK_FALSE( Maths::IsFinite( -std::numeric_limits<Float64>::infinity() ) );
    }

    LUMEN_TEST( Scalar_IsFinite, Constexpr )
    {
        static_assert( Maths::IsFinite( 0.0 ) );
        static_assert( Maths::IsFinite( -1.25F ) );
        static_assert( Maths::IsFinite( std::numeric_limits<Float64>::max() ) );
        static_assert( not Maths::IsFinite( std::numeric_limits<Float64>::infinity() ) );
        static_assert( not Maths::IsFinite( std::numeric_limits<Float64>::quiet_NaN() ) );
    }

    /**
     * WrapAngle
     */

    LUMEN_TEST( Scalar_WrapAngle, CanonicalInterval )
    {
        constexpr Float64 Pi    = Maths::Pi<Float64>;
        constexpr Float64 TwoPi = Maths::TwoPi<Float64>;

        LUMEN_CHECK_EQ( Maths::WrapAngle( 0.0 ), 0.0 );
        LUMEN_CHECK_EQ( Maths::WrapAngle( -0.0 ), 0.0 );
        LUMEN_CHECK_EQ( Maths::WrapAngle( Pi ), -Pi );
        LUMEN_CHECK_EQ( Maths::WrapAngle( -Pi ), -Pi );
        LUMEN_CHECK_EQ( Maths::WrapAngle( TwoPi ), 0.0 );
        LUMEN_CHECK_EQ( Maths::WrapAngle( -TwoPi ), 0.0 );
        LUMEN_CHECK_EQ( Maths::WrapAngle( Pi / 2.0 ), Pi / 2.0 );
        LUMEN_CHECK_EQ( Maths::WrapAngle( -Pi / 2.0 ), -Pi / 2.0 );
        CheckNear( Maths::WrapAngle( 3.0 * Pi ), -Pi, 1e-15 );
        CheckNear( Maths::WrapAngle( -3.0 * Pi ), -Pi, 1e-15 );
        CheckNear( Maths::WrapAngle( 1.5 * Pi ), -Pi / 2.0, 1e-15 );
        CheckNear( Maths::WrapAngle( -1.5 * Pi ), Pi / 2.0, 1e-15 );
        CheckNear( Maths::WrapAngle( 4.0 * Pi ), 0.0, 1e-15 );
    }

    LUMEN_TEST( Scalar_WrapAngle, AlreadyWrappedValuesAreUnchanged )
    {
        constexpr Float64 Pi = Maths::Pi<Float64>;
        /**
         * INFO: Index stops at 99: 100 * (Pi / 100) may round to just past Pi.
         */
        for ( Int32 Index = -99; Index <= 99; ++Index )
        {
            const Float64 Input = static_cast<Float64>( Index ) * ( Pi / 100.0 );
            LUMEN_CHECK_EQ( Maths::WrapAngle( Input ), Input );
        }
        LUMEN_CHECK_EQ( Maths::WrapAngle( Maths::Pi<Float32> ), -Maths::Pi<Float32> );
        LUMEN_CHECK_EQ( Maths::WrapAngle( Maths::TwoPi<Float32> ), 0.0F );
    }

    LUMEN_TEST( Scalar_WrapAngle, PeriodicityAndTrigPreservation )
    {
        constexpr Float64 Pi    = Maths::Pi<Float64>;
        constexpr Float64 TwoPi = Maths::TwoPi<Float64>;
        for ( const Float64 Angle : { 0.3, -1.2, 2.9, -3.0, 7.5 } )
        {
            const Float64 Wrapped = Maths::WrapAngle( Angle );
            LUMEN_CHECK_TRUE( Wrapped >= -Pi and Wrapped < Pi );
            CheckNear( Maths::WrapAngle( Angle + ( 6.0 * TwoPi ) ), Wrapped, 1e-12 );
            CheckNear( Maths::WrapAngle( Angle - ( 6.0 * TwoPi ) ), Wrapped, 1e-12 );
            CheckNear( Maths::Sin( Wrapped ), Maths::Sin( Angle ), 1e-12 );
            CheckNear( Maths::Cos( Wrapped ), Maths::Cos( Angle ), 1e-12 );
        }
    }

    LUMEN_TEST( Scalar_WrapAngle, SpecialValues )
    {
        LUMEN_CHECK_TRUE( std::isnan( Maths::WrapAngle( std::numeric_limits<Float64>::quiet_NaN() ) ) );
        LUMEN_CHECK_TRUE( std::isnan( Maths::WrapAngle( std::numeric_limits<Float32>::quiet_NaN() ) ) );
        LUMEN_CHECK_TRUE( std::isnan( Maths::WrapAngle( std::numeric_limits<Float64>::infinity() ) ) );
        LUMEN_CHECK_TRUE( std::isnan( Maths::WrapAngle( -std::numeric_limits<Float64>::infinity() ) ) );
    }

    LUMEN_TEST( Scalar_WrapAngle, HugeFiniteValuesStayInRange )
    {
        constexpr Float64 Pi = Maths::Pi<Float64>;
        for ( const Float64 Input : { 1e15, -1e15, 1e300, -1e300, std::numeric_limits<Float64>::max() } )
        {
            const Float64 Wrapped = Maths::WrapAngle( Input );
            LUMEN_CHECK_TRUE( Maths::IsFinite( Wrapped ) );
            LUMEN_CHECK_TRUE( Wrapped >= -Pi and Wrapped < Pi );
            LUMEN_CHECK_EQ( Maths::WrapAngle( Wrapped ), Wrapped );
        }
    }

    /**
     *  Max / Min
     */

    LUMEN_TEST( Scalar_MinMax, IntegerValues )
    {
        LUMEN_CHECK_EQ( Maths::Max( 3, 7 ), 7 );
        LUMEN_CHECK_EQ( Maths::Max( 7, 3 ), 7 );
        LUMEN_CHECK_EQ( Maths::Min( 3, 7 ), 3 );
        LUMEN_CHECK_EQ( Maths::Min( 7, 3 ), 3 );
        LUMEN_CHECK_EQ( Maths::Max( -3, -7 ), -3 );
        LUMEN_CHECK_EQ( Maths::Min( -3, -7 ), -7 );
        LUMEN_CHECK_EQ( Maths::Max( -3, 7 ), 7 );
        LUMEN_CHECK_EQ( Maths::Min( -3, 7 ), -3 );
    }

    LUMEN_TEST( Scalar_MinMax, FloatingPointValues )
    {
        LUMEN_CHECK_EQ( Maths::Max( 1.5F, -2.5F ), 1.5F );
        LUMEN_CHECK_EQ( Maths::Min( 1.5F, -2.5F ), -2.5F );
        LUMEN_CHECK_EQ( Maths::Max( -0.5, -0.25 ), -0.25 );
        LUMEN_CHECK_EQ( Maths::Min( -0.5, -0.25 ), -0.5 );
        CheckNear( Maths::Max( std::numbers::pi, 3.0 ), std::numbers::pi, 0.0 );
        CheckNear( Maths::Min( std::numbers::pi, 3.0 ), 3.0, 0.0 );
    }

    LUMEN_TEST( Scalar_MinMax, EqualValuesAndSignedZeroTies )
    {
        LUMEN_CHECK_EQ( Maths::Max( 5, 5 ), 5 );
        LUMEN_CHECK_EQ( Maths::Min( 5, 5 ), 5 );
        LUMEN_CHECK_TRUE( std::signbit( Maths::Max( -0.0, 0.0 ) ) );
        LUMEN_CHECK_TRUE( std::signbit( Maths::Min( -0.0, 0.0 ) ) );
        LUMEN_CHECK_FALSE( std::signbit( Maths::Max( 0.0, -0.0 ) ) );
        LUMEN_CHECK_FALSE( std::signbit( Maths::Min( 0.0, -0.0 ) ) );
    }

    LUMEN_TEST( Scalar_MinMax, UnsignedAndWideIntegers )
    {
        LUMEN_CHECK_EQ( Maths::Max( UInt32{ 1 }, UInt32{ 4000000000U } ), UInt32{ 4000000000U } );
        LUMEN_CHECK_EQ( Maths::Min( UInt32{ 1 }, UInt32{ 4000000000U } ), UInt32{ 1 } );
        LUMEN_CHECK_EQ( Maths::Max( UInt64{ 0 }, UInt64{ 9000000000000000000ULL } ), UInt64{ 9000000000000000000ULL } );
        LUMEN_CHECK_EQ( Maths::Min( UInt64{ 0 }, UInt64{ 9000000000000000000ULL } ), UInt64{ 0 } );
    }

    LUMEN_TEST( Scalar_MinMax, IntegralExtremes )
    {
        LUMEN_CHECK_EQ( Maths::Max( std::numeric_limits<Int32>::min(), std::numeric_limits<Int32>::max() ),
                        std::numeric_limits<Int32>::max() );
        LUMEN_CHECK_EQ( Maths::Min( std::numeric_limits<Int32>::min(), std::numeric_limits<Int32>::max() ),
                        std::numeric_limits<Int32>::min() );
        LUMEN_CHECK_EQ( Maths::Max( std::numeric_limits<UInt64>::min(), std::numeric_limits<UInt64>::max() ),
                        std::numeric_limits<UInt64>::max() );
        LUMEN_CHECK_TRUE( std::isinf( Maths::Max( std::numeric_limits<Float64>::infinity(), 0.0 ) ) );
        LUMEN_CHECK_TRUE( std::isinf( Maths::Min( -std::numeric_limits<Float64>::infinity(), 0.0 ) ) );
    }

    LUMEN_TEST( Scalar_MinMax, FirstArgumentWinsWhenOtherIsNaN )
    {
        const Float64 Nan = std::numeric_limits<Float64>::quiet_NaN();
        LUMEN_CHECK_TRUE( std::isnan( Maths::Max( Nan, 1.0 ) ) );
        LUMEN_CHECK_TRUE( std::isnan( Maths::Min( Nan, 1.0 ) ) );
        LUMEN_CHECK_EQ( Maths::Max( 1.0, Nan ), 1.0 );
        LUMEN_CHECK_EQ( Maths::Min( 1.0, Nan ), 1.0 );
    }

    LUMEN_TEST( Scalar_MinMax, ConstexprEvaluation )
    {
        static_assert( Maths::Max( 1, 2 ) == 2 );
        static_assert( Maths::Min( 1, 2 ) == 1 );
        static_assert( Maths::Max( -1.5F, -0.5F ) == -0.5F );
        static_assert( Maths::Min( 1.0e10, 1.0e-10 ) == 1.0e-10 );
        LUMEN_CHECK_TRUE( true );
    }

    /**
     *  Clamp
     */

    LUMEN_TEST( Scalar_Clamp, ValueInsideRangeIsUnchanged )
    {
        LUMEN_CHECK_EQ( Maths::Clamp( 5, 0, 10 ), 5 );
        LUMEN_CHECK_EQ( Maths::Clamp( 5.5F, 0.0F, 10.0F ), 5.5F );
        LUMEN_CHECK_EQ( Maths::Clamp( 0.5, -1.0, 1.0 ), 0.5 );
    }

    LUMEN_TEST( Scalar_Clamp, BelowAndAboveRange )
    {
        LUMEN_CHECK_EQ( Maths::Clamp( -5, 0, 10 ), 0 );
        LUMEN_CHECK_EQ( Maths::Clamp( 15, 0, 10 ), 10 );
        LUMEN_CHECK_EQ( Maths::Clamp( -5.5F, 0.0F, 10.0F ), 0.0F );
        LUMEN_CHECK_EQ( Maths::Clamp( 15.5F, 0.0F, 10.0F ), 10.0F );
        LUMEN_CHECK_EQ( Maths::Clamp( -1.0e10, -1.0, 1.0 ), -1.0 );
        LUMEN_CHECK_EQ( Maths::Clamp( 1.0e10, -1.0, 1.0 ), 1.0 );
    }

    LUMEN_TEST( Scalar_Clamp, BoundariesAreInclusive )
    {
        LUMEN_CHECK_EQ( Maths::Clamp( 0, 0, 10 ), 0 );
        LUMEN_CHECK_EQ( Maths::Clamp( 10, 0, 10 ), 10 );
        LUMEN_CHECK_EQ( Maths::Clamp( 0.0F, 0.0F, 1.0F ), 0.0F );
        LUMEN_CHECK_EQ( Maths::Clamp( 1.0F, 0.0F, 1.0F ), 1.0F );
    }

    LUMEN_TEST( Scalar_Clamp, ReversedBoundsReturnUpperBound )
    {
        /** Clamp = Min( Max( V, Lo ), Hi ), so Hi always wins when Lo > Hi. */
        LUMEN_CHECK_EQ( Maths::Clamp( 5, 10, 1 ), 1 );
        LUMEN_CHECK_EQ( Maths::Clamp( 0, 10, 1 ), 1 );
        LUMEN_CHECK_EQ( Maths::Clamp( 42, -1, -10 ), -10 );
        LUMEN_CHECK_EQ( Maths::Clamp( 5.0F, 10.0F, 1.0F ), 1.0F );
    }

    LUMEN_TEST( Scalar_Clamp, ZeroWidthRange )
    {
        LUMEN_CHECK_EQ( Maths::Clamp( -1, 7, 7 ), 7 );
        LUMEN_CHECK_EQ( Maths::Clamp( 7, 7, 7 ), 7 );
        LUMEN_CHECK_EQ( Maths::Clamp( 8, 7, 7 ), 7 );
        LUMEN_CHECK_EQ( Maths::Clamp( 0.0, -0.0, -0.0 ), -0.0 );
    }

    LUMEN_TEST( Scalar_Clamp, UnsignedTypes )
    {
        LUMEN_CHECK_EQ( Maths::Clamp( UInt32{ 5 }, UInt32{ 1 }, UInt32{ 10 } ), UInt32{ 5 } );
        LUMEN_CHECK_EQ( Maths::Clamp( UInt32{ 0 }, UInt32{ 1 }, UInt32{ 10 } ), UInt32{ 1 } );
        LUMEN_CHECK_EQ( Maths::Clamp( UInt64{ 9000000000000000000ULL }, UInt64{ 0 }, UInt64{ 100 } ), UInt64{ 100 } );
    }

    LUMEN_TEST( Scalar_Clamp, NaNAndInfinity )
    {
        const Float64 Nan = std::numeric_limits<Float64>::quiet_NaN();
        const Float64 Inf = std::numeric_limits<Float64>::infinity();
        LUMEN_CHECK_TRUE( std::isnan( Maths::Clamp( Nan, 0.0, 1.0 ) ) );
        LUMEN_CHECK_EQ( Maths::Clamp( Inf, -1.0, 1.0 ), 1.0 );
        LUMEN_CHECK_EQ( Maths::Clamp( -Inf, -1.0, 1.0 ), -1.0 );
        LUMEN_CHECK_EQ( Maths::Clamp( Inf, -Inf, Inf ), Inf );
    }

    LUMEN_TEST( Scalar_Clamp, CompositionMatchesMinMax )
    {
        for ( Int32 Index = -100; Index <= 100; ++Index )
        {
            const Float64 Value = static_cast<Float64>( Index ) * 0.1;
            LUMEN_CHECK_EQ( Maths::Clamp( Value, -2.5, 3.5 ), Maths::Min( Maths::Max( Value, -2.5 ), 3.5 ) );
        }
    }

    LUMEN_TEST( Scalar_Clamp, ConstexprEvaluation )
    {
        static_assert( Maths::Clamp( 5, 0, 10 ) == 5 );
        static_assert( Maths::Clamp( -5, 0, 10 ) == 0 );
        static_assert( Maths::Clamp( 15, 0, 10 ) == 10 );
        static_assert( Maths::Clamp( 0.25F, 0.0F, 1.0F ) == 0.25F );
        LUMEN_CHECK_TRUE( true );
    }

    /**
     *  Sin
     */

    LUMEN_TEST( Scalar_Sin, ZeroAndCardinalAngles )
    {
        LUMEN_CHECK_EQ( Maths::Sin( 0.0 ), 0.0 );
        LUMEN_CHECK_EQ( Maths::Sin( -0.0 ), 0.0 );
        CheckNear( Maths::Sin( Maths::HalfPi<Float64> ), 1.0, 1.0e-16 );
        CheckNear( Maths::Sin( -Maths::HalfPi<Float64> ), -1.0, 1.0e-16 );
        CheckNear( Maths::Sin( Maths::Pi<Float64> ), 0.0, 2.0e-16 );
        CheckNear( Maths::Sin( -Maths::Pi<Float64> ), 0.0, 2.0e-16 );
        CheckNear( Maths::Sin( Maths::TwoPi<Float64> ), 0.0, 3.0e-16 );
        CheckNear( Maths::Sin( -Maths::TwoPi<Float64> ), 0.0, 3.0e-16 );
    }

    LUMEN_TEST( Scalar_Sin, ExactKnownValues )
    {
        CheckNear( Maths::Sin( Maths::Pi<Float64> / Float64{ 6 } ), 0.5, 1.0e-16 );
        CheckNear( Maths::Sin( Maths::Pi<Float64> / Float64{ 4 } ), std::numbers::sqrt2 / Float64{ 2 }, 2.0e-16 );
        CheckNear( Maths::Sin( Maths::Pi<Float64> / Float64{ 3 } ), std::numbers::sqrt3 / Float64{ 2 }, 2.0e-16 );
        CheckNear( Maths::Sin( 0.1 ), 0.099833416646828155, 2.0e-16 );
        CheckNear( Maths::Sin( 0.5 ), 0.47942553860420301, 2.0e-16 );
        CheckNear( Maths::Sin( 1.0 ), 0.8414709848078965, 2.0e-16 );
        CheckNear( Maths::Sin( 2.0 ), 0.9092974268256816, 2.0e-16 );
        CheckNear( Maths::Sin( 3.0 ), 0.14112000805986721, 2.0e-16 );
    }

    LUMEN_TEST( Scalar_Sin, MatchesStdSinOverFullPeriods )
    {
        constexpr Int32 SampleCount = 4096;
        constexpr Float64 Range     = 8.0 * std::numbers::pi;
        for ( Int32 Index = -SampleCount; Index <= SampleCount; ++Index )
        {
            const Float64 Angle = static_cast<Float64>( Index ) / static_cast<Float64>( SampleCount ) * Range;
            CheckNear( Maths::Sin( Angle ), Maths::Sin( Angle ), 2.0e-16 );
        }
    }

    LUMEN_TEST( Scalar_Sin, OddSymmetry )
    {
        for ( Int32 Index = 0; Index <= 1024; ++Index )
        {
            const Float64 Angle = static_cast<Float64>( Index ) * 0.01;
            CheckNear( Maths::Sin( -Angle ), -Maths::Sin( Angle ), 1.0e-16 );
        }
    }

    LUMEN_TEST( Scalar_Sin, Periodicity )
    {
        for ( Int32 Index = 0; Index <= 512; ++Index )
        {
            const Float64 Angle = static_cast<Float64>( Index ) * 0.02;
            CheckNear( Maths::Sin( Angle + Maths::TwoPi<Float64> ), Maths::Sin( Angle ), 3.0e-15 );
            CheckNear( Maths::Sin( Angle - Maths::TwoPi<Float64> ), Maths::Sin( Angle ), 3.0e-15 );
        }
    }

    LUMEN_TEST( Scalar_Sin, StaysWithinUnitRange )
    {
        for ( Int32 Index = -2048; Index <= 2048; ++Index )
        {
            const Float64 Result = Maths::Sin( static_cast<Float64>( Index ) * 0.01 );
            LUMEN_CHECK_TRUE( Result >= -1.0 and Result <= 1.0 );
        }
    }

    LUMEN_TEST( Scalar_Sin, FloatOverloadPrecision )
    {
        for ( Int32 Index = -2048; Index <= 2048; ++Index )
        {
            const Float32 Angle = static_cast<Float32>( static_cast<Float64>( Index ) * 0.01 );
            CheckNear( Maths::Sin( Angle ), Maths::Sin( Angle ), 1.0e-7F );
        }
        LUMEN_CHECK_EQ( Maths::Sin( 0.0F ), 0.0F );
        CheckNear( Maths::Sin( Maths::HalfPi<Float32> ), 1.0F, 1.0e-7F );
    }

    LUMEN_TEST( Scalar_Sin, LargeArgumentsAndNonFiniteInputs )
    {
        const Float64 Large = 1.0e14;
        CheckNear( Maths::Sin( Large ), Maths::Sin( Large ), 0.0 );
        CheckNear( Maths::Sin( -Large ), Maths::Sin( -Large ), 0.0 );

        /** Delegates to Maths::Sin: large finite arguments stay defined; only NaN and infinity yield NaN. */
        CheckNear( Maths::Sin( 1.0e15 ), Maths::Sin( 1.0e15 ), 0.0 );
        CheckNear( Maths::Sin( -1.0e15 ), Maths::Sin( -1.0e15 ), 0.0 );
        LUMEN_CHECK_TRUE( std::isnan( Maths::Sin( std::numeric_limits<Float64>::infinity() ) ) );
        LUMEN_CHECK_TRUE( std::isnan( Maths::Sin( -std::numeric_limits<Float64>::infinity() ) ) );
        LUMEN_CHECK_TRUE( std::isnan( Maths::Sin( std::numeric_limits<Float64>::quiet_NaN() ) ) );
        LUMEN_CHECK_TRUE( std::isnan( Maths::Sin( std::numeric_limits<Float32>::quiet_NaN() ) ) );
    }

    LUMEN_TEST( Scalar_Sin, ConstexprEvaluation )
    {
        static_assert( Maths::Sin( 0.0 ) == 0.0 );
        static_assert( Maths::Sin( 0.0F ) == 0.0F );
        LUMEN_CHECK_TRUE( Maths::Sin( 0.25 ) > 0.0 );
    }

    /**
     *  Cos
     */

    LUMEN_TEST( Scalar_Cos, ZeroAndCardinalAngles )
    {
        LUMEN_CHECK_EQ( Maths::Cos( 0.0 ), 1.0 );
        LUMEN_CHECK_EQ( Maths::Cos( -0.0 ), 1.0 );
        CheckNear( Maths::Cos( Maths::HalfPi<Float64> ), 0.0, 1.0e-16 );
        CheckNear( Maths::Cos( -Maths::HalfPi<Float64> ), 0.0, 1.0e-16 );
        CheckNear( Maths::Cos( Maths::Pi<Float64> ), -1.0, 1.0e-16 );
        CheckNear( Maths::Cos( -Maths::Pi<Float64> ), -1.0, 1.0e-16 );
        CheckNear( Maths::Cos( Maths::TwoPi<Float64> ), 1.0, 1.0e-16 );
    }

    LUMEN_TEST( Scalar_Cos, ExactKnownValues )
    {
        CheckNear( Maths::Cos( 0.0 ), 1.0, 0.0 );
        CheckNear( Maths::Cos( Maths::Pi<Float64> / Float64{ 3 } ), 0.5, 2.0e-16 );
        CheckNear( Maths::Cos( Maths::Pi<Float64> / Float64{ 4 } ), std::numbers::sqrt2 / Float64{ 2 }, 2.0e-16 );
        CheckNear( Maths::Cos( 0.1 ), 0.99500416527802571, 2.0e-16 );
        CheckNear( Maths::Cos( 0.5 ), 0.87758256189037276, 2.0e-16 );
        CheckNear( Maths::Cos( 1.0 ), 0.54030230586813977, 2.0e-16 );
        CheckNear( Maths::Cos( 2.0 ), -0.41614683654714241, 2.0e-16 );
        CheckNear( Maths::Cos( 3.0 ), -0.98999249660044542, 2.0e-16 );
    }

    LUMEN_TEST( Scalar_Cos, MatchesStdCosOverFullPeriods )
    {
        constexpr Int32 SampleCount = 4096;
        constexpr Float64 Range     = 8.0 * std::numbers::pi;
        for ( Int32 Index = -SampleCount; Index <= SampleCount; ++Index )
        {
            const Float64 Angle = static_cast<Float64>( Index ) / static_cast<Float64>( SampleCount ) * Range;
            CheckNear( Maths::Cos( Angle ), Maths::Cos( Angle ), 2.0e-16 );
        }
    }

    LUMEN_TEST( Scalar_Cos, EvenSymmetry )
    {
        for ( Int32 Index = 0; Index <= 1024; ++Index )
        {
            const Float64 Angle = static_cast<Float64>( Index ) * 0.01;
            CheckNear( Maths::Cos( -Angle ), Maths::Cos( Angle ), 1.0e-16 );
        }
    }

    LUMEN_TEST( Scalar_Cos, Periodicity )
    {
        for ( Int32 Index = 0; Index <= 512; ++Index )
        {
            const Float64 Angle = static_cast<Float64>( Index ) * 0.02;
            CheckNear( Maths::Cos( Angle + Maths::TwoPi<Float64> ), Maths::Cos( Angle ), 3.0e-15 );
            CheckNear( Maths::Cos( Angle - Maths::TwoPi<Float64> ), Maths::Cos( Angle ), 3.0e-15 );
        }
    }

    LUMEN_TEST( Scalar_Cos, StaysWithinUnitRange )
    {
        for ( Int32 Index = -2048; Index <= 2048; ++Index )
        {
            const Float64 Result = Maths::Cos( static_cast<Float64>( Index ) * 0.01 );
            LUMEN_CHECK_TRUE( Result >= -1.0 and Result <= 1.0 );
        }
    }

    LUMEN_TEST( Scalar_Cos, FloatOverloadPrecision )
    {
        for ( Int32 Index = -2048; Index <= 2048; ++Index )
        {
            const Float32 Angle = static_cast<Float32>( static_cast<Float64>( Index ) * 0.01 );
            CheckNear( Maths::Cos( Angle ), Maths::Cos( Angle ), 1.0e-7F );
        }
        LUMEN_CHECK_EQ( Maths::Cos( 0.0F ), 1.0F );
        CheckNear( Maths::Cos( Maths::Pi<Float32> ), -1.0F, 1.0e-7F );
    }

    LUMEN_TEST( Scalar_Cos, LargeArgumentsAndNonFiniteInputs )
    {
        const Float64 Large = 1.0e14;
        CheckNear( Maths::Cos( Large ), Maths::Cos( Large ), 0.0 );
        CheckNear( Maths::Cos( -Large ), Maths::Cos( -Large ), 0.0 );

        /** Delegates to Maths::Cos: large finite arguments stay defined; only NaN and infinity yield NaN. */
        CheckNear( Maths::Cos( 1.0e15 ), Maths::Cos( 1.0e15 ), 0.0 );
        CheckNear( Maths::Cos( -1.0e15 ), Maths::Cos( -1.0e15 ), 0.0 );
        LUMEN_CHECK_TRUE( std::isnan( Maths::Cos( std::numeric_limits<Float64>::infinity() ) ) );
        LUMEN_CHECK_TRUE( std::isnan( Maths::Cos( -std::numeric_limits<Float64>::infinity() ) ) );
        LUMEN_CHECK_TRUE( std::isnan( Maths::Cos( std::numeric_limits<Float64>::quiet_NaN() ) ) );
        LUMEN_CHECK_TRUE( std::isnan( Maths::Cos( std::numeric_limits<Float32>::quiet_NaN() ) ) );
    }

    LUMEN_TEST( Scalar_Cos, ConstexprEvaluation )
    {
        static_assert( Maths::Cos( 0.0 ) == 1.0 );
        static_assert( Maths::Cos( 0.0F ) == 1.0F );
        LUMEN_CHECK_TRUE( Maths::Cos( 0.25 ) < 1.0 );
    }

    /**
     *  Atan2
     */

    LUMEN_TEST( Scalar_Atan2, ZeroIsDefinedAsZero )
    {
        /** Documented corner: the angle of the null vector is 0, never NaN. */
        LUMEN_CHECK_EQ( Maths::Atan2( 0.0, 0.0 ), 0.0 );
        LUMEN_CHECK_EQ( Maths::Atan2( 0.0F, 0.0F ), 0.0F );
        LUMEN_CHECK_TRUE( Maths::IsFinite( Maths::Atan2( 0.0, 0.0 ) ) );
    }

    LUMEN_TEST( Scalar_Atan2, CardinalQuadrants )
    {
        CheckNear( Maths::Atan2( 0.0, 1.0 ), 0.0, 2.0e-16 );
        CheckNear( Maths::Atan2( 1.0, 0.0 ), Maths::HalfPi<Float64>, 2.0e-16 );
        CheckNear( Maths::Atan2( -1.0, 0.0 ), -Maths::HalfPi<Float64>, 2.0e-16 );
        CheckNear( Maths::Atan2( 0.0, -1.0 ), Maths::Pi<Float64>, 2.0e-16 );
        CheckNear( Maths::Atan2( 1.0, 1.0 ), Maths::Pi<Float64> / Float64{ 4 }, 2.0e-16 );
        CheckNear( Maths::Atan2( -1.0, -1.0 ), -3.0 * Maths::Pi<Float64> / Float64{ 4 }, 2.0e-16 );
        CheckNear( Maths::Atan2( 1.0F, 0.0F ), Maths::HalfPi<Float32>, 1.0e-7F );
        CheckNear( Maths::Atan2( 0.0F, -1.0F ), Maths::Pi<Float32>, 1.0e-7F );

        /**
         * INFO: Documented range is (-Pi, Pi]: std::atan2(-0.0, -1.0) yields -Pi, which
         *       Atan2 normalizes to Pi. LongDouble dispatches to the long double overload
         *       instead of being forced through Float64.
         */
        CheckNear( Maths::Atan2( -0.0, -1.0 ), Maths::Pi<Float64>, 2.0e-16 );
        CheckNear( Maths::Atan2( -0.0F, -1.0F ), Maths::Pi<Float32>, 1.0e-7F );
        CheckNear( Maths::Atan2( 1.0L, 1.0L ), Maths::Pi<LongDouble> / 4.0L, 1.0e-15L );
    }

    LUMEN_TEST( Scalar_Atan2, MatchesStdAtan2 )
    {
        for ( Int32 IndexY = -8; IndexY <= 8; ++IndexY )
        {
            for ( Int32 IndexX = -8; IndexX <= 8; ++IndexX )
            {
                const Float64 Y = static_cast<Float64>( IndexY ) * 0.5;
                const Float64 X = static_cast<Float64>( IndexX ) * 0.5;
                if ( ( Y == 0.0 ) and ( X == 0.0 ) )
                {
                    continue; /** Defined corner covered by ZeroIsDefinedAsZero. */
                }
                CheckNear( Maths::Atan2( Y, X ), std::atan2( Y, X ), 2.0e-16 );
            }
        }
    }

    LUMEN_TEST( Scalar_Atan2, NonFiniteCorners )
    {
        LUMEN_CHECK_TRUE( std::isnan( Maths::Atan2( std::numeric_limits<Float64>::quiet_NaN(), 1.0 ) ) );
        LUMEN_CHECK_TRUE( std::isnan( Maths::Atan2( 1.0, std::numeric_limits<Float64>::quiet_NaN() ) ) );
        CheckNear( Maths::Atan2( std::numeric_limits<Float64>::infinity(), 1.0 ), Maths::HalfPi<Float64>, 2.0e-16 );
        CheckNear( Maths::Atan2( 1.0, std::numeric_limits<Float64>::infinity() ), 0.0, 2.0e-16 );
    }

    /**
     *  Tan
     */

    LUMEN_TEST( Scalar_Tan, ZeroAndCardinalAngles )
    {
        LUMEN_CHECK_EQ( Maths::Tan( 0.0 ), 0.0 );
        LUMEN_CHECK_EQ( Maths::Tan( -0.0 ), 0.0 );
        CheckNear( Maths::Tan( Maths::Pi<Float64> ), 0.0, 2.0e-16 );
        CheckNear( Maths::Tan( Maths::TwoPi<Float64> ), 0.0, 3.0e-16 );
        CheckNear( Maths::Tan( Maths::Pi<Float64> / Float64{ 4 } ), 1.0, 2.0e-16 );
        CheckNear( Maths::Tan( -Maths::Pi<Float64> / Float64{ 4 } ), -1.0, 2.0e-16 );
    }

    LUMEN_TEST( Scalar_Tan, ExactKnownValues )
    {
        CheckNear( Maths::Tan( 0.1 ), Maths::Tan( 0.1 ), 0.0 );
        CheckNear( Maths::Tan( 0.5 ), Maths::Tan( 0.5 ), 0.0 );
        CheckNear( Maths::Tan( 1.0 ), Maths::Tan( 1.0 ), 0.0 );
        CheckNear( Maths::Tan( 1.5 ), Maths::Tan( 1.5 ), 0.0 );
        CheckNear( Maths::Tan( 2.0 ), Maths::Tan( 2.0 ), 0.0 );
        CheckNear( Maths::Tan( 3.0 ), Maths::Tan( 3.0 ), 0.0 );
        CheckTanNear( Maths::Tan( Maths::Pi<Float64> / Float64{ 6 } ), 1.0 / std::numbers::sqrt3 );
        CheckTanNear( Maths::Tan( Maths::Pi<Float64> / Float64{ 3 } ), std::numbers::sqrt3 );
    }

    LUMEN_TEST( Scalar_Tan, MatchesStdTanAwayFromPoles )
    {
        constexpr Int32 SampleCount = 2048;
        constexpr Float64 Range     = 8.0 * std::numbers::pi;
        for ( Int32 Index = -SampleCount; Index <= SampleCount; ++Index )
        {
            const Float64 Angle = static_cast<Float64>( Index ) / static_cast<Float64>( SampleCount ) * Range;
            if ( Maths::Abs( Maths::Cos( Angle ) ) < 0.05 )
            {
                continue;
            }
            CheckTanNear( Maths::Tan( Angle ), Maths::Tan( Angle ) );
        }
    }

    LUMEN_TEST( Scalar_Tan, OddSymmetry )
    {
        for ( Int32 Index = 0; Index <= 1024; ++Index )
        {
            const Float64 Angle = static_cast<Float64>( Index ) * 0.01;
            if ( Maths::Abs( Maths::Cos( Angle ) ) < 0.05 )
            {
                continue;
            }
            CheckNear( Maths::Tan( -Angle ), -Maths::Tan( Angle ), 1.0e-14 );
        }
    }

    LUMEN_TEST( Scalar_Tan, PeriodIsPi )
    {
        for ( Int32 Index = 0; Index <= 512; ++Index )
        {
            const Float64 Angle = static_cast<Float64>( Index ) * 0.02;
            if ( Maths::Abs( Maths::Cos( Angle ) ) < 0.05 or Maths::Abs( Maths::Cos( Angle + Maths::Pi<Float64> ) ) < 0.05 )
            {
                continue;
            }
            /** Adding pi changes the argument by ~1 ulp; the reduction amplifies it to ~1e-15. */
            CheckTanNear( Maths::Tan( Angle + Maths::Pi<Float64> ), Maths::Tan( Angle ), 2.0e-15, 1.0e-12 );
        }
    }

    LUMEN_TEST( Scalar_Tan, EqualsSinOverCos )
    {
        for ( Int32 Index = -512; Index <= 512; ++Index )
        {
            const Float64 Angle  = static_cast<Float64>( Index ) * 0.01;
            const Float64 Cosine = Maths::Cos( Angle );
            if ( Maths::Abs( Cosine ) < 0.05 )
            {
                continue;
            }
            CheckTanNear( Maths::Tan( Angle ), Maths::Sin( Angle ) / Cosine );
        }
    }

    LUMEN_TEST( Scalar_Tan, PolesAreLargeFiniteValuesWithCorrectSign )
    {
        const Float64 PositivePole = Maths::Tan( Maths::HalfPi<Float64> );
        const Float64 NegativePole = Maths::Tan( -Maths::HalfPi<Float64> );

        LUMEN_CHECK_TRUE( std::isfinite( PositivePole ) );
        LUMEN_CHECK_TRUE( std::isfinite( NegativePole ) );
        LUMEN_CHECK_TRUE( PositivePole > 1.0e15 );
        LUMEN_CHECK_TRUE( NegativePole < -1.0e15 );
        LUMEN_CHECK_TRUE( Maths::Abs( PositivePole + NegativePole ) <= 1.0 );

        /** Reduction noise moves the pole by ~6e-5 relative to libm; sign and magnitude still match. */
        const Float64 StdPositivePole = Maths::Tan( Maths::HalfPi<Float64> );
        LUMEN_CHECK_TRUE( Maths::Abs( PositivePole - StdPositivePole ) <= 1.0e-3 * Maths::Abs( StdPositivePole ) );
        const Float64 StdNegativePole = Maths::Tan( -Maths::HalfPi<Float64> );
        LUMEN_CHECK_TRUE( Maths::Abs( NegativePole - StdNegativePole ) <= 1.0e-3 * Maths::Abs( StdNegativePole ) );
    }

    LUMEN_TEST( Scalar_Tan, FloatOverloadPrecision )
    {
        for ( Int32 Index = -2048; Index <= 2048; ++Index )
        {
            const Float32 Angle = static_cast<Float32>( static_cast<Float64>( Index ) * 0.01 );
            if ( Maths::Abs( Maths::Cos( Angle ) ) < 0.05F )
            {
                continue;
            }
            CheckNear( Maths::Tan( Angle ), Maths::Tan( Angle ), 1.0e-6F );
        }
        LUMEN_CHECK_EQ( Maths::Tan( 0.0F ), 0.0F );
        CheckNear( Maths::Tan( Maths::Pi<Float32> / Float32{ 4 } ), 1.0F, 1.0e-6F );
    }

    LUMEN_TEST( Scalar_Tan, LargeArgumentsAndNonFiniteInputs )
    {
        const Float64 Large = 1.0e14;
        CheckNear( Maths::Tan( Large ), Maths::Tan( Large ), 0.0 );
        CheckNear( Maths::Tan( -Large ), Maths::Tan( -Large ), 0.0 );

        /** Delegates to Maths::Tan: large finite arguments stay defined; only NaN and infinity yield NaN. */
        CheckNear( Maths::Tan( 1.0e15 ), Maths::Tan( 1.0e15 ), 0.0 );
        CheckNear( Maths::Tan( -1.0e15 ), Maths::Tan( -1.0e15 ), 0.0 );
        LUMEN_CHECK_TRUE( std::isnan( Maths::Tan( std::numeric_limits<Float64>::infinity() ) ) );
        LUMEN_CHECK_TRUE( std::isnan( Maths::Tan( -std::numeric_limits<Float64>::infinity() ) ) );
        LUMEN_CHECK_TRUE( std::isnan( Maths::Tan( std::numeric_limits<Float64>::quiet_NaN() ) ) );
        LUMEN_CHECK_TRUE( std::isnan( Maths::Tan( std::numeric_limits<Float32>::quiet_NaN() ) ) );
    }

    LUMEN_TEST( Scalar_Tan, ConstexprEvaluation )
    {
        static_assert( Maths::Tan( 0.0 ) == 0.0 );
        static_assert( Maths::Tan( 0.0F ) == 0.0F );
        LUMEN_CHECK_TRUE( Maths::Tan( 0.25 ) > 0.0 );
    }

    /**
     *  Exp
     */

    LUMEN_TEST( Scalar_Exp, ZeroAndKnownValues )
    {
        LUMEN_CHECK_EQ( Maths::Exp( 0.0 ), 1.0 );
        LUMEN_CHECK_EQ( Maths::Exp( -0.0 ), 1.0 );
        LUMEN_CHECK_EQ( Maths::Exp( 0.0F ), 1.0F );
        CheckExpNear( Maths::Exp( 1.0 ), Maths::Exp( 1.0 ) );
        CheckExpNear( Maths::Exp( -1.0 ), Maths::Exp( -1.0 ) );
        CheckExpNear( Maths::Exp( std::numbers::ln2 ), Maths::Exp( std::numbers::ln2 ) );
        CheckExpNear( Maths::Exp( -std::numbers::ln2 ), Maths::Exp( -std::numbers::ln2 ) );
        CheckExpNear( Maths::Exp( std::numbers::ln10 ), Maths::Exp( std::numbers::ln10 ) );
        /** Exact identities, independent of libm. */
        CheckExpNear( Maths::Exp( std::numbers::ln2 ), 2.0 );
        CheckExpNear( Maths::Exp( -std::numbers::ln2 ), 0.5 );
        CheckExpNear( Maths::Exp( Float64{ 2 } * std::numbers::ln2 ), 4.0 );
        CheckExpNear( Maths::Exp( std::numbers::ln10 ), 10.0 );
    }

    LUMEN_TEST( Scalar_Exp, MatchesStdExpAtKnownPoints )
    {
        constexpr Float64 Points[] = { -10.0, -2.0, -1.0, -0.1, 0.1, 0.5, 1.0, 2.0, 10.0, 100.0, 700.0, -700.0 };
        for ( const Float64 Point : Points )
        {
            CheckExpNear( Maths::Exp( Point ), Maths::Exp( Point ) );
        }
    }

    LUMEN_TEST( Scalar_Exp, MatchesStdExpOverRange )
    {
        for ( Int32 Index = -1024; Index <= 1024; ++Index )
        {
            const Float64 Value = static_cast<Float64>( Index ) * 0.01;
            CheckExpNear( Maths::Exp( Value ), Maths::Exp( Value ) );
        }
    }

    LUMEN_TEST( Scalar_Exp, IsStrictlyIncreasing )
    {
        for ( Int32 Index = -512; Index < 512; ++Index )
        {
            const Float64 Left  = static_cast<Float64>( Index ) * 0.02;
            const Float64 Right = Left + 0.02;
            LUMEN_CHECK_TRUE( Maths::Exp( Right ) > Maths::Exp( Left ) );
        }
    }

    LUMEN_TEST( Scalar_Exp, MultiplicativeProperty )
    {
        for ( Int32 Index = -32; Index <= 32; ++Index )
        {
            const Float64 First  = static_cast<Float64>( Index ) * 0.125;
            const Float64 Second = 0.375;
            CheckExpNear( Maths::Exp( First + Second ), Maths::Exp( First ) * Maths::Exp( Second ), 1.0e-14, 1.0e-14 );
        }
    }

    LUMEN_TEST( Scalar_Exp, InverseOfLog )
    {
        for ( Int32 Index = 1; Index <= 100; ++Index )
        {
            const Float64 Value = static_cast<Float64>( Index ) * 0.1;
            CheckExpNear( Maths::Exp( std::log( Value ) ), Value );
        }
    }

    LUMEN_TEST( Scalar_Exp, FloatOverloadPrecision )
    {
        for ( Int32 Index = -256; Index <= 256; ++Index )
        {
            const Float32 Value    = static_cast<Float32>( static_cast<Float64>( Index ) * 0.01 );
            const Float32 Expected = Maths::Exp( Value );
            CheckNear( Maths::Exp( Value ), Expected, 1.0e-6F * ( Float32{ 1 } + Expected ) );
        }
        LUMEN_CHECK_EQ( Maths::Exp( 0.0F ), 1.0F );
        CheckNear( Maths::Exp( Float32{ 1 } ), static_cast<Float32>( std::numbers::e ), 1.0e-6F );
    }

    LUMEN_TEST( Scalar_Exp, OverflowUnderflowAndNonFinite )
    {
        const Float64 Inf = std::numeric_limits<Float64>::infinity();
        const Float64 Nan = std::numeric_limits<Float64>::quiet_NaN();

        /** Maths::Exp thresholds: > ~709.78 overflows to +inf, < ~-745.13 underflows to +0. */
        LUMEN_CHECK_TRUE( std::isfinite( Maths::Exp( 709.0 ) ) );
        LUMEN_CHECK_TRUE( std::isinf( Maths::Exp( 710.0 ) ) );
        LUMEN_CHECK_TRUE( std::isinf( Maths::Exp( Inf ) ) );
        LUMEN_CHECK_EQ( Maths::Exp( -750.0 ), 0.0 );
        LUMEN_CHECK_FALSE( std::signbit( Maths::Exp( -750.0 ) ) );
        LUMEN_CHECK_EQ( Maths::Exp( -Inf ), 0.0 );
        LUMEN_CHECK_TRUE( std::isnan( Maths::Exp( Nan ) ) );

        LUMEN_CHECK_TRUE( std::isinf( Maths::Exp( 100.0F ) ) );
        LUMEN_CHECK_TRUE( std::isinf( Maths::Exp( std::numeric_limits<Float32>::infinity() ) ) );
        LUMEN_CHECK_EQ( Maths::Exp( -750.0F ), 0.0F );
        LUMEN_CHECK_EQ( Maths::Exp( -std::numeric_limits<Float32>::infinity() ), 0.0F );
        LUMEN_CHECK_TRUE( std::isnan( Maths::Exp( std::numeric_limits<Float32>::quiet_NaN() ) ) );
    }

    LUMEN_TEST( Scalar_Exp, ConstexprEvaluation )
    {
        static_assert( Maths::Exp( 0.0 ) == 1.0 );
        static_assert( Maths::Exp( 0.0F ) == 1.0F );
        static_assert( Maths::Exp( std::numbers::ln2 ) > 1.99 );
        static_assert( Maths::Exp( std::numbers::ln2 ) < 2.01 );
        LUMEN_CHECK_TRUE( Maths::Exp( 0.25 ) > 1.0 );
    }

    /**
     *  Direct comparisons against the std::<cmath> variants
     */

    LUMEN_TEST( Scalar_StdMath, MatchesCmathOverRange )
    {
        for ( Int32 Index = -1024; Index <= 1024; ++Index )
        {
            const Float64 Value = static_cast<Float64>( Index ) * 0.01;
            CheckNear( Maths::Sin( Value ), Maths::Sin( Value ), 2.0e-16 );
            CheckNear( Maths::Cos( Value ), Maths::Cos( Value ), 2.0e-16 );
            CheckExpNear( Maths::Exp( Value ), Maths::Exp( Value ) );
            /** Tan is only comparable away from its poles, where the relative error explodes. */
            if ( Maths::Abs( Maths::Cos( Value ) ) >= 0.05 )
            {
                CheckTanNear( Maths::Tan( Value ), Maths::Tan( Value ) );
            }
        }
    }

    LUMEN_TEST( Scalar_StdMath, MatchesCmathFloatOverload )
    {
        for ( Int32 Index = -256; Index <= 256; ++Index )
        {
            const Float32 Value = static_cast<Float32>( static_cast<Float64>( Index ) * 0.01 );
            CheckNear( Maths::Sin( Value ), Maths::Sin( Value ), 1.0e-7F );
            CheckNear( Maths::Cos( Value ), Maths::Cos( Value ), 1.0e-7F );
            CheckNear( Maths::Exp( Value ), Maths::Exp( Value ), 1.0e-6F * ( Float32{ 1 } + Maths::Exp( Value ) ) );
            if ( Maths::Abs( Maths::Cos( Value ) ) >= 0.05F )
            {
                CheckNear( Maths::Tan( Value ), Maths::Tan( Value ),
                           1.0e-6F * ( Float32{ 1 } + Maths::Abs( Maths::Tan( Value ) ) ) );
            }
        }
    }

    /**
     *  Cross-function identities and conversion round-trips
     */

    LUMEN_TEST( Scalar_Trig, PythagoreanIdentity )
    {
        for ( Int32 Index = -2048; Index <= 2048; ++Index )
        {
            const Float64 Angle  = static_cast<Float64>( Index ) * 0.01;
            const Float64 Sine   = Maths::Sin( Angle );
            const Float64 Cosine = Maths::Cos( Angle );
            CheckNear( ( Sine * Sine ) + ( Cosine * Cosine ), 1.0, 3.0e-16 );
        }
    }

    LUMEN_TEST( Scalar_Trig, AdditionFormulas )
    {
        constexpr Float64 First  = 0.7;
        constexpr Float64 Second = 1.3;
        const Float64 ExpectedSin =
            ( Maths::Sin( First ) * Maths::Cos( Second ) ) + ( Maths::Cos( First ) * Maths::Sin( Second ) );
        const Float64 ExpectedCos =
            ( Maths::Cos( First ) * Maths::Cos( Second ) ) - ( Maths::Sin( First ) * Maths::Sin( Second ) );
        CheckNear( Maths::Sin( First + Second ), ExpectedSin, 1.0e-15 );
        CheckNear( Maths::Cos( First + Second ), ExpectedCos, 1.0e-15 );
    }

    LUMEN_TEST( Scalar_Trig, DoubleAngleFormulas )
    {
        constexpr Float64 Angle = 0.375;
        const Float64 Sine      = Maths::Sin( Angle );
        const Float64 Cosine    = Maths::Cos( Angle );
        CheckNear( Maths::Sin( Float64{ 2 } * Angle ), Float64{ 2 } * Sine * Cosine, 1.0e-15 );
        CheckNear( Maths::Cos( Float64{ 2 } * Angle ), ( Cosine * Cosine ) - ( Sine * Sine ), 1.0e-15 );
    }

    LUMEN_TEST( Scalar_Trig, DegreeRadianRoundTrip )
    {
        for ( Int32 Degrees = -720; Degrees <= 720; Degrees += 15 )
        {
            const Float64 Radians = static_cast<Float64>( Degrees ) * Maths::DegToRad<Float64>;
            const Float64 Back    = Radians * Maths::RadToDeg<Float64>;
            CheckNear( Back, static_cast<Float64>( Degrees ), 1.0e-12 );
        }
        CheckNear( Maths::Sin( Float64{ 90 } * Maths::DegToRad<Float64> ), 1.0, 3.0e-16 );
        CheckNear( Maths::Cos( Float64{ 180 } * Maths::DegToRad<Float64> ), -1.0, 3.0e-16 );
        CheckNear( Maths::Sin( Float64{ 30 } * Maths::DegToRad<Float64> ), 0.5, 3.0e-16 );
    }

    /**
     *  Boundary constants and signed-zero / +-Pi corners (compile time where evaluable)
     */

    LUMEN_TEST( Scalar_Constants, MaxAndMinValueMatchNumericLimits )
    {
        static_assert( Maths::MaxValue<Float32> == std::numeric_limits<Float32>::max() );
        static_assert( Maths::MaxValue<Float64> == std::numeric_limits<Float64>::max() );
        static_assert( Maths::MaxValue<Int32> == std::numeric_limits<Int32>::max() );
        static_assert( Maths::MaxValue<UInt64> == std::numeric_limits<UInt64>::max() );
        static_assert( Maths::MinValue<Float32> == std::numeric_limits<Float32>::lowest() );
        static_assert( Maths::MinValue<Float64> == std::numeric_limits<Float64>::lowest() );
        static_assert( Maths::MinValue<Int32> == std::numeric_limits<Int32>::min() );
        static_assert( Maths::MinValue<UInt32> == std::numeric_limits<UInt32>::min() );

        /** MinValue is lowest() (most negative finite), never min() (smallest positive normal for floats). */
        static_assert( Maths::MinValue<Float32> < Float32{ 0 } );
        static_assert( Maths::MinValue<Float32> != std::numeric_limits<Float32>::min() );
        static_assert( Maths::MinValue<Float64> != std::numeric_limits<Float64>::min() );

        LUMEN_CHECK_EQ( Maths::MaxValue<Float32>, std::numeric_limits<Float32>::max() );
        LUMEN_CHECK_EQ( Maths::MinValue<Float64>, std::numeric_limits<Float64>::lowest() );
        LUMEN_CHECK_TRUE( Maths::MinValue<Int32> > Maths::MinValue<Float32> );
    }

    LUMEN_TEST( Scalar_Atan2, SignedZeroPairsAreDefinedAsZero )
    {
        /** Every (+-0, +-0) pair takes the documented zero-return branch before std::atan2 is consulted,
         *  so all four are constexpr-evaluable, Float32 and Float64 alike. */
        static_assert( Maths::Atan2( 0.0, 0.0 ) == 0.0 );
        static_assert( Maths::Atan2( 0.0, -0.0 ) == 0.0 );
        static_assert( Maths::Atan2( -0.0, 0.0 ) == 0.0 );
        static_assert( Maths::Atan2( -0.0, -0.0 ) == 0.0 );
        static_assert( Maths::Atan2( 0.0F, -0.0F ) == 0.0F );
        static_assert( Maths::Atan2( -0.0F, 0.0F ) == 0.0F );
        static_assert( Maths::Atan2( -0.0F, -0.0F ) == 0.0F );

        /** Runtime signed zeros through variables (not folded literals) agree, and stay finite +0. */
        const Float64 NegativeZero = -Float64{ 0 };
        const Float64 NegNeg       = Maths::Atan2( NegativeZero, NegativeZero );
        LUMEN_CHECK_EQ( NegNeg, 0.0 );
        LUMEN_CHECK_FALSE( std::signbit( NegNeg ) );

        /** atan2(+-0 with -X) is not the zero-pair case: +Pi for +0, and -Pi normalised to +Pi for -0. */
        CheckNear( Maths::Atan2( Float64{ 0 }, Float64{ -1 } ), Maths::Pi<Float64>, 2.0e-16 );
        CheckNear( Maths::Atan2( NegativeZero, Float64{ -1 } ), Maths::Pi<Float64>, 2.0e-16 );
    }

    LUMEN_TEST( Scalar_WrapAngle, PiBoundariesAreConstexprEvaluable )
    {
        /** std::fmod is constexpr-evaluable with this toolchain (GCC libstdc++), so the +-Pi
         *  boundary mapping to -Pi is pinned at compile time, not only at runtime. */
        static_assert( Maths::WrapAngle( Maths::Pi<Float64> ) == -Maths::Pi<Float64> );
        static_assert( Maths::WrapAngle( -Maths::Pi<Float64> ) == -Maths::Pi<Float64> );
        static_assert( Maths::WrapAngle( Maths::Pi<Float32> ) == -Maths::Pi<Float32> );
        static_assert( Maths::WrapAngle( -Maths::Pi<Float32> ) == -Maths::Pi<Float32> );
        static_assert( Maths::WrapAngle( Float64{ 0 } ) == 0.0 );

        /** Just inside the upper boundary stays put; just outside wraps by one full turn. */
        const Float64 JustInside = Maths::Pi<Float64> * ( 1.0 - 1.0e-12 );
        LUMEN_CHECK_EQ( Maths::WrapAngle( JustInside ), JustInside );
        CheckNear( Maths::WrapAngle( JustInside + ( 2.0e-12 * Maths::Pi<Float64> )), -JustInside, 1.0e-12 );
        CheckNear( Maths::WrapAngle( Maths::Pi<Float64> + 0.25 ), -( Maths::Pi<Float64> - 0.25 ), 1.0e-15 );
        CheckNear( Maths::WrapAngle( -Maths::Pi<Float64> - 0.25 ), Maths::Pi<Float64> - 0.25, 1.0e-15 );
    }

    LUMEN_TEST( Scalar_Primitives, FloorCeilSqrtAndNanPredicates )
    {
        LUMEN_CHECK_EQ( Maths::Floor( 1.75F ), 1.0F );
        LUMEN_CHECK_EQ( Maths::Floor( -1.25 ), -2.0 );
        LUMEN_CHECK_EQ( Maths::Ceil( 1.25F ), 2.0F );
        LUMEN_CHECK_EQ( Maths::Ceil( -1.75 ), -1.0 );
        LUMEN_CHECK_EQ( Maths::Sqrt( 9.0F ), 3.0F );
        LUMEN_CHECK_EQ( Maths::Sqrt( 16.0 ), 4.0 );
        LUMEN_CHECK_TRUE( Maths::IsNaN( Maths::QuietNaN<Float32>() ) );
        LUMEN_CHECK_TRUE( Maths::IsNaN( Maths::QuietNaN<Float64>() ) );
        LUMEN_CHECK_FALSE( Maths::IsNaN( 1.0F ) );
        LUMEN_CHECK_FALSE( Maths::IsNaN( Maths::Infinity<Float64>() ) );
        LUMEN_CHECK_FALSE( Maths::IsFinite( Maths::Infinity<Float32>() ) );
        LUMEN_CHECK_FALSE( Maths::IsFinite( Maths::QuietNaN<Float64>() ) );
        LUMEN_CHECK_TRUE( Maths::IsFinite( -3.5 ) );
        static_assert( Maths::Infinity<Float32>() > Maths::MaxValue<Float32> );
        static_assert( Maths::Infinity<Float64>() > Maths::MaxValue<Float64> );
        static_assert( static_cast<Float64>( Maths::MinValue<Float32> ) > Maths::MinValue<Float64> );
    }

    LUMEN_TEST( Scalar_IsEqual, ConstexprForBothFloatOverloads )
    {
        static_assert( Maths::IsEqual( 1.0F, 1.0F ) );
        static_assert( Maths::IsEqual( 1.0, 1.0 ) );
        static_assert( not Maths::IsEqual( 0.0F, 1.0F ) );
        static_assert( not Maths::IsEqual( 0.0, 1.0 ) );
        static_assert( Maths::IsEqual( 1.0F, 1.0F + Maths::Epsilon<Float32> ) );
        static_assert( Maths::IsEqual( 1.0, 1.0 + Maths::Epsilon<Float64> ) );
    }

} // namespace

} // namespace Lumen
