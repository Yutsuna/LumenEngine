/**
 * @file SIMDTests.cpp
 * @brief Direct functional tests for the Maths SIMD registers: generic (all platforms),
 *        SSE (guarded by LUMEN_SIMD_SSE) and NEON (guarded by LUMEN_SIMD_NEON).
 */

#include <Maths/Matrix.hpp>
#include <Maths/SIMD/SIMD.hpp>
#include <Maths/SIMD/SIMDTypes.hpp>
#include <Maths/Vec.hpp>
#include <Tests/UnitTest.hpp>

#include <cmath>
#include <cstring>
#include <limits>

#if defined( LUMEN_SIMD_SSE )
    #include <Maths/SIMD/Backend/SIMDSSE.hpp>
#endif

#if defined( LUMEN_SIMD_NEON )
    #include <Maths/SIMD/Backend/SIMDNeon.hpp>
#endif

namespace Lumen
{

namespace
{

    /**
     *  Shared helpers: lane extraction works for every backend through StoreUnaligned.
     */

    template <typename RegisterType> void CheckLanes ( const RegisterType &Register, const Float32 ExpectedLanes[4] )
    {
        Float32 Lanes[4]{};
        Register.StoreUnaligned( Lanes );
        for ( USize LaneIndex = 0; LaneIndex < 4; ++LaneIndex )
        {
            LUMEN_CHECK_EQ( Lanes[LaneIndex], ExpectedLanes[LaneIndex] );
        }
    }

    /* */

    template <typename RegisterType> void ExerciseRegisterApi ()
    {
        using Register = RegisterType;

        const Float32 Expected1234[4] = { 1.0F, 2.0F, 3.0F, 4.0F };
        CheckLanes( Register::FromScalars( 1.0F, 2.0F, 3.0F, 4.0F ), Expected1234 );

        const Float32 ExpectedBroadcast[4] = { -2.5F, -2.5F, -2.5F, -2.5F };
        CheckLanes( Register::Broadcast( -2.5F ), ExpectedBroadcast );

        const Register Left  = Register::FromScalars( 8.0F, -3.0F, 5.0F, 7.0F );
        const Register Right = Register::FromScalars( 2.0F, 3.0F, -1.0F, 7.0F );

        const Float32 ExpectedAdd[4] = { 10.0F, 0.0F, 4.0F, 14.0F };
        CheckLanes( Left.Add( Right ), ExpectedAdd );

        const Float32 ExpectedSub[4] = { 6.0F, -6.0F, 6.0F, 0.0F };
        CheckLanes( Left.Sub( Right ), ExpectedSub );

        const Float32 ExpectedMul[4] = { 16.0F, -9.0F, -5.0F, 49.0F };
        CheckLanes( Left.Mul( Right ), ExpectedMul );

        const Float32 ExpectedDiv[4] = { 4.0F, -1.0F, -5.0F, 1.0F };
        CheckLanes( Left.Div( Right ), ExpectedDiv );

        const Float32 ExpectedMin[4] = { 2.0F, -3.0F, -1.0F, 7.0F };
        CheckLanes( Left.Min( Right ), ExpectedMin );

        const Float32 ExpectedMax[4] = { 8.0F, 3.0F, 5.0F, 7.0F };
        CheckLanes( Left.Max( Right ), ExpectedMax );

        const Float32 ExpectedNegated[4] = { -8.0F, 3.0F, -5.0F, -7.0F };
        CheckLanes( Left.Negate(), ExpectedNegated );

        /** Shuffles rotate only the first three lanes; lane 3 is preserved. */
        const Register Sequence      = Register::FromScalars( 1.0F, 2.0F, 3.0F, 4.0F );
        const Float32 ExpectedYZX[4] = { 2.0F, 3.0F, 1.0F, 4.0F };
        CheckLanes( Sequence.ShuffleYZX(), ExpectedYZX );
        const Float32 ExpectedZXY[4] = { 3.0F, 1.0F, 2.0F, 4.0F };
        CheckLanes( Sequence.ShuffleZXY(), ExpectedZXY );
        CheckLanes( Sequence.ShuffleYZX().ShuffleZXY(), Expected1234 );
        CheckLanes( Sequence.ShuffleYZX().ShuffleYZX().ShuffleYZX(), Expected1234 );

        /** HorizontalSum groups ((lane0 + lane2) + (lane1 + lane3)) on every backend:
         *  with lanes (2^24, 1, -2^24, 1) the grouped sum is (0) + (2) = 2, while a
         *  sequential (((a+b)+c)+d) sum would round 2^24+1 and produce 1. */
        LUMEN_CHECK_EQ( Sequence.HorizontalSum(), 10.0F );
        const Register GroupingProbe = Register::FromScalars( 16777216.0F, 1.0F, -16777216.0F, 1.0F );
        LUMEN_CHECK_EQ( GroupingProbe.HorizontalSum(), 2.0F );

        /** Aligned load/store round trip (16-byte aligned buffers, valid on every backend). */
        alignas( 16 ) Float32 AlignedSource[4] = { 9.0F, -8.0F, 7.0F, -6.0F };
        alignas( 16 ) Float32 AlignedTarget[4]{};
        const Float32 ExpectedAligned[4] = { 9.0F, -8.0F, 7.0F, -6.0F };
        const Register Loaded            = Register::Load( AlignedSource );
        CheckLanes( Loaded, ExpectedAligned );
        Loaded.Store( AlignedTarget );
        for ( USize LaneIndex = 0; LaneIndex < 4; ++LaneIndex )
        {
            LUMEN_CHECK_EQ( AlignedTarget[LaneIndex], ExpectedAligned[LaneIndex] );
        }

        /** Unaligned load/store at a one-float offset. */
        Float32 OffsetBuffer[6]     = { 99.0F, 1.0F, 2.0F, 3.0F, 4.0F, 99.0F };
        const Register OffsetLoaded = Register::LoadUnaligned( &OffsetBuffer[1] );
        CheckLanes( OffsetLoaded, Expected1234 );

        Float32 OffsetTarget[6] = { 99.0F, 0.0F, 0.0F, 0.0F, 0.0F, 99.0F };
        OffsetLoaded.Negate().StoreUnaligned( &OffsetTarget[1] );
        const Float32 ExpectedNegatedSequence[4] = { -1.0F, -2.0F, -3.0F, -4.0F };
        for ( USize LaneIndex = 0; LaneIndex < 4; ++LaneIndex )
        {
            LUMEN_CHECK_EQ( OffsetTarget[LaneIndex + 1], ExpectedNegatedSequence[LaneIndex] );
        }
        LUMEN_CHECK_EQ( OffsetTarget[0], 99.0F );
        LUMEN_CHECK_EQ( OffsetTarget[5], 99.0F );

        /** IEEE division edges: x/0 = +-inf, 0/0 = NaN, on the generic and native backends alike. */
        const Register Dividend = Register::FromScalars( 1.0F, 0.0F, -1.0F, 0.0F );
        const Register Divisor  = Register::FromScalars( 0.0F, 1.0F, 0.0F, 0.0F );
        Float32 QuotientLanes[4]{};
        Dividend.Div( Divisor ).StoreUnaligned( QuotientLanes );
        LUMEN_CHECK_TRUE( std::isinf( QuotientLanes[0] ) and not std::signbit( QuotientLanes[0] ) );
        LUMEN_CHECK_EQ( QuotientLanes[1], 0.0F );
        LUMEN_CHECK_TRUE( std::isinf( QuotientLanes[2] ) and std::signbit( QuotientLanes[2] ) );
        LUMEN_CHECK_TRUE( std::isnan( QuotientLanes[3] ) );

        /** Negating an all-zero register yields negative zeros on every backend. */
        Float32 NegatedZeroLanes[4]{};
        Register::FromScalars( 0.0F, 0.0F, 0.0F, 0.0F ).Negate().StoreUnaligned( NegatedZeroLanes );
        for ( USize LaneIndex = 0; LaneIndex < 4; ++LaneIndex )
        {
            LUMEN_CHECK_EQ( NegatedZeroLanes[LaneIndex], 0.0F );
            LUMEN_CHECK_TRUE( std::signbit( NegatedZeroLanes[LaneIndex] ) );
        }
    }

    /* */

#if defined( LUMEN_SIMD_SSE ) or defined( LUMEN_SIMD_NEON )
    /**
     *  Direct MatrixMul4x4 / MatrixScalarMul4x4 (SSE and NEON backends share this exercise).
     *  Column-major flat storage: A rows [[1,2,3,4],[5,6,7,8],[9,10,11,12],[13,14,15,16]],
     *  B is the translation by (1,2,3), so A*B columns 0..2 equal A's and column 3 is
     *  Acol0 + 2*Acol1 + 3*Acol2 + Acol3 = (18, 46, 74, 102).
     */

    void ExerciseDirectMatrixMul ()
    {
        alignas( 16 ) Float32 Left[16]  = { 1.0F, 5.0F, 9.0F,  13.0F, 2.0F, 6.0F, 10.0F, 14.0F,
                                            3.0F, 7.0F, 11.0F, 15.0F, 4.0F, 8.0F, 12.0F, 16.0F };
        alignas( 16 ) Float32 Right[16] = { 1.0F, 0.0F, 0.0F, 0.0F, 0.0F, 1.0F, 0.0F, 0.0F,
                                            0.0F, 0.0F, 1.0F, 0.0F, 1.0F, 2.0F, 3.0F, 1.0F };
        alignas( 16 ) Float32 Result[16]{};
        const Float32 Expected[16] = { 1.0F, 5.0F, 9.0F,  13.0F, 2.0F,  6.0F,  10.0F, 14.0F,
                                       3.0F, 7.0F, 11.0F, 15.0F, 18.0F, 46.0F, 74.0F, 102.0F };

        Maths::SIMD::MatrixMul4x4( Left, Right, Result );
        for ( USize ElementIndex = 0; ElementIndex < 16; ++ElementIndex )
        {
            LUMEN_CHECK_EQ( Result[ElementIndex], Expected[ElementIndex] );
        }

        /** Cross-check against the TMatrix operator (which dispatches to this very function
         *  at runtime on SSE/NEON, and to the scalar loop only in constant evaluation). */
        const Maths::FMat4x4f LeftMatrix{ Maths::FVec4f( 1.0F, 5.0F, 9.0F, 13.0F ), Maths::FVec4f( 2.0F, 6.0F, 10.0F, 14.0F ),
                                          Maths::FVec4f( 3.0F, 7.0F, 11.0F, 15.0F ), Maths::FVec4f( 4.0F, 8.0F, 12.0F, 16.0F ) };
        const Maths::FMat4x4f RightMatrix{ Maths::FVec4f( 1.0F, 0.0F, 0.0F, 0.0F ), Maths::FVec4f( 0.0F, 1.0F, 0.0F, 0.0F ),
                                           Maths::FVec4f( 0.0F, 0.0F, 1.0F, 0.0F ), Maths::FVec4f( 1.0F, 2.0F, 3.0F, 1.0F ) };
        const Maths::FMat4x4f Product = LeftMatrix * RightMatrix;
        for ( USize ColumnIndex = 0; ColumnIndex < 4; ++ColumnIndex )
        {
            for ( USize RowIndex = 0; RowIndex < 4; ++RowIndex )
            {
                LUMEN_CHECK_EQ( Result[ColumnIndex * 4 + RowIndex], Product( RowIndex, ColumnIndex ) );
            }
        }

        /** Identity on the right is a no-op. */
        alignas( 16 ) Float32 IdentityFlat[16] = { 1.0F, 0.0F, 0.0F, 0.0F, 0.0F, 1.0F, 0.0F, 0.0F,
                                                   0.0F, 0.0F, 1.0F, 0.0F, 0.0F, 0.0F, 0.0F, 1.0F };
        alignas( 16 ) Float32 IdentityResult[16]{};
        Maths::SIMD::MatrixMul4x4( Left, IdentityFlat, IdentityResult );
        for ( USize ElementIndex = 0; ElementIndex < 16; ++ElementIndex )
        {
            LUMEN_CHECK_EQ( IdentityResult[ElementIndex], Left[ElementIndex] );
        }
    }

    /* */

    void ExerciseDirectMatrixScalarMul ()
    {
        alignas( 16 ) Float32 Matrix[16] = { 1.0F, -2.0F,  3.0F,  -4.0F,  5.0F,  -6.0F,  7.0F,  -8.0F,
                                             9.0F, -10.0F, 11.0F, -12.0F, 13.0F, -14.0F, 15.0F, -16.0F };
        alignas( 16 ) Float32 Result[16]{};

        Maths::SIMD::MatrixScalarMul4x4( Matrix, Float32{ 2 }, Result );
        for ( USize ElementIndex = 0; ElementIndex < 16; ++ElementIndex )
        {
            LUMEN_CHECK_EQ( Result[ElementIndex], Matrix[ElementIndex] * 2.0F );
        }

        Maths::SIMD::MatrixScalarMul4x4( Matrix, Float32{ -1 }, Result );
        for ( USize ElementIndex = 0; ElementIndex < 16; ++ElementIndex )
        {
            LUMEN_CHECK_EQ( Result[ElementIndex], -Matrix[ElementIndex] );
        }

        Maths::SIMD::MatrixScalarMul4x4( Matrix, Float32{ 0 }, Result );
        for ( USize ElementIndex = 0; ElementIndex < 16; ++ElementIndex )
        {
            LUMEN_CHECK_EQ( Result[ElementIndex], 0.0F );
        }
    }
#endif

    /**
     *  FGenericFloat32x4 (instantiable on every platform, no backend macro needed)
     */

    static_assert( alignof( Maths::SIMD::FGenericFloat32x4 ) == 16 );
    static_assert( sizeof( Maths::SIMD::FGenericFloat32x4 ) == 16 );
    static_assert( Concepts::CIsSame<Maths::SIMD::FGenericFloat32x4::ValueType, Float32> );
    static_assert( Concepts::CIsSame<Maths::SIMD::FSimdRegisterF32, Maths::SIMD::TSimdRegister<Float32>> );
    static_assert( Concepts::CIsSame<Maths::SIMD::FSimdRegisterI32, Maths::SIMD::TSimdRegister<Int32>> );
    static_assert( Maths::SIMD::Concepts::CSIMDType<Float32> );
    static_assert( Maths::SIMD::Concepts::CSIMDType<Int32> );
    static_assert( not Maths::SIMD::Concepts::CSIMDType<Float64> );
    static_assert( not Maths::SIMD::Concepts::CSIMDType<UInt32> );

    LUMEN_TEST( GenericFloat32x4, DefaultConstructsToZero )
    {
        const Maths::SIMD::FGenericFloat32x4 Register;
        LUMEN_CHECK_EQ( Register.Data[0], 0.0F );
        LUMEN_CHECK_EQ( Register.Data[1], 0.0F );
        LUMEN_CHECK_EQ( Register.Data[2], 0.0F );
        LUMEN_CHECK_EQ( Register.Data[3], 0.0F );
        LUMEN_CHECK_EQ( Register.HorizontalSum(), 0.0F );

        /** Value-initialisation is zero too. */
        const Maths::SIMD::FGenericFloat32x4 ValueInitialised{};
        LUMEN_CHECK_EQ( ValueInitialised.HorizontalSum(), 0.0F );
    }

    LUMEN_TEST( GenericFloat32x4, DirectLaneAccessAndCommonApi )
    {
        Maths::SIMD::FGenericFloat32x4 Register;
        Register.Data[1] = 42.0F;
        LUMEN_CHECK_EQ( Register.Data[1], 42.0F );
        LUMEN_CHECK_EQ( Register.HorizontalSum(), 42.0F );

        ExerciseRegisterApi<Maths::SIMD::FGenericFloat32x4>();
    }

    LUMEN_TEST( GenericFloat32x4, LoadAndStoreOnUnalignedMemory )
    {
        /** The generic backend has no alignment contract at all: offset pointers work for Load too. */
        Float32 Buffer[7]                           = { 0.0F, 5.0F, 6.0F, 7.0F, 8.0F, 0.0F, 0.0F };
        const Maths::SIMD::FGenericFloat32x4 Loaded = Maths::SIMD::FGenericFloat32x4::Load( &Buffer[1] );
        const Float32 Expected[4]                   = { 5.0F, 6.0F, 7.0F, 8.0F };
        CheckLanes( Loaded, Expected );

        Float32 Target[7]{};
        Loaded.Store( &Target[2] );
        for ( USize LaneIndex = 0; LaneIndex < 4; ++LaneIndex )
        {
            LUMEN_CHECK_EQ( Target[LaneIndex + 2], Expected[LaneIndex] );
        }
    }

#if defined( LUMEN_SIMD_SSE )
    /**
     *  FSSEFloat32x4 (executed on x86-64 / SSE2 hosts)
     */

    static_assert( Concepts::CIsSame<Maths::SIMD::FSimdFloat, Maths::SIMD::FSSEFloat32x4> );
    static_assert( alignof( Maths::SIMD::FSSEFloat32x4 ) == 16 );

    LUMEN_TEST( SSEFloat32x4, DefaultConstructsToZero )
    {
        const Maths::SIMD::FSSEFloat32x4 Register;
        Float32 Lanes[4] = { 9.0F, 9.0F, 9.0F, 9.0F };
        Register.StoreUnaligned( Lanes );
        for ( USize LaneIndex = 0; LaneIndex < 4; ++LaneIndex )
        {
            LUMEN_CHECK_EQ( Lanes[LaneIndex], 0.0F );
        }
        LUMEN_CHECK_EQ( Register.HorizontalSum(), 0.0F );
    }

    LUMEN_TEST( SSEFloat32x4, ExplicitRegisterConstructor )
    {
        /** _mm_set_ps(e3, e2, e1, e0): lanes low-to-high are (1, 2, 3, 4). */
        const Maths::SIMD::FSSEFloat32x4 Register( _mm_set_ps( 4.0F, 3.0F, 2.0F, 1.0F ) );
        const Float32 Expected[4] = { 1.0F, 2.0F, 3.0F, 4.0F };
        CheckLanes( Register, Expected );
    }

    LUMEN_TEST( SSEFloat32x4, CommonApiMatchesGenericResults )
    {
        ExerciseRegisterApi<Maths::SIMD::FSSEFloat32x4>();

        /** Explicit lane-by-lane parity against the generic backend for one mixed operation set. */
        const Maths::SIMD::FSSEFloat32x4 SseLeft         = Maths::SIMD::FSSEFloat32x4::FromScalars( 8.0F, -3.0F, 5.0F, 7.0F );
        const Maths::SIMD::FSSEFloat32x4 SseRight        = Maths::SIMD::FSSEFloat32x4::FromScalars( 2.0F, 3.0F, -1.0F, 7.0F );
        const Maths::SIMD::FGenericFloat32x4 GenericLeft = Maths::SIMD::FGenericFloat32x4::FromScalars( 8.0F, -3.0F, 5.0F, 7.0F );
        const Maths::SIMD::FGenericFloat32x4 GenericRight =
            Maths::SIMD::FGenericFloat32x4::FromScalars( 2.0F, 3.0F, -1.0F, 7.0F );

        Float32 SseLanes[4]{};
        Float32 GenericLanes[4]{};
        SseLeft.Mul( SseRight ).Sub( SseLeft ).StoreUnaligned( SseLanes );
        GenericLeft.Mul( GenericRight ).Sub( GenericLeft ).StoreUnaligned( GenericLanes );
        for ( USize LaneIndex = 0; LaneIndex < 4; ++LaneIndex )
        {
            LUMEN_CHECK_EQ( SseLanes[LaneIndex], GenericLanes[LaneIndex] );
        }
        LUMEN_CHECK_EQ( SseLeft.HorizontalSum(), GenericLeft.HorizontalSum() );
        LUMEN_CHECK_EQ( SseLeft.ShuffleYZX().HorizontalSum(), GenericLeft.ShuffleYZX().HorizontalSum() );
    }

    LUMEN_TEST( SSEMatrixDirect, MatrixMulAndScalarMul4x4 )
    {
        ExerciseDirectMatrixMul();
        ExerciseDirectMatrixScalarMul();
    }
#endif

#if defined( LUMEN_SIMD_NEON )
    /**
     *  FNeonFloat32x4 (compile-only on non-ARM64 hosts: correct-by-construction mirrors of the SSE tests)
     */

    static_assert( Concepts::CIsSame<Maths::SIMD::FSimdFloat, Maths::SIMD::FNeonFloat32x4> );
    static_assert( alignof( Maths::SIMD::FNeonFloat32x4 ) == 16 );

    LUMEN_TEST( NeonFloat32x4, DefaultConstructsToZero )
    {
        const Maths::SIMD::FNeonFloat32x4 Register;
        Float32 Lanes[4] = { 9.0F, 9.0F, 9.0F, 9.0F };
        Register.StoreUnaligned( Lanes );
        for ( USize LaneIndex = 0; LaneIndex < 4; ++LaneIndex )
        {
            LUMEN_CHECK_EQ( Lanes[LaneIndex], 0.0F );
        }
        LUMEN_CHECK_EQ( Register.HorizontalSum(), 0.0F );
    }

    LUMEN_TEST( NeonFloat32x4, ExplicitRegisterConstructor )
    {
        const Maths::SIMD::FNeonFloat32x4 Register( vdupq_n_f32( 2.0F ) );
        const Float32 Expected[4] = { 2.0F, 2.0F, 2.0F, 2.0F };
        CheckLanes( Register, Expected );
    }

    LUMEN_TEST( NeonFloat32x4, CommonApiMatchesGenericResults )
    {
        ExerciseRegisterApi<Maths::SIMD::FNeonFloat32x4>();

        const Maths::SIMD::FNeonFloat32x4 NeonLeft       = Maths::SIMD::FNeonFloat32x4::FromScalars( 8.0F, -3.0F, 5.0F, 7.0F );
        const Maths::SIMD::FNeonFloat32x4 NeonRight      = Maths::SIMD::FNeonFloat32x4::FromScalars( 2.0F, 3.0F, -1.0F, 7.0F );
        const Maths::SIMD::FGenericFloat32x4 GenericLeft = Maths::SIMD::FGenericFloat32x4::FromScalars( 8.0F, -3.0F, 5.0F, 7.0F );
        const Maths::SIMD::FGenericFloat32x4 GenericRight =
            Maths::SIMD::FGenericFloat32x4::FromScalars( 2.0F, 3.0F, -1.0F, 7.0F );

        Float32 NeonLanes[4]{};
        Float32 GenericLanes[4]{};
        NeonLeft.Mul( NeonRight ).Sub( NeonLeft ).StoreUnaligned( NeonLanes );
        GenericLeft.Mul( GenericRight ).Sub( GenericLeft ).StoreUnaligned( GenericLanes );
        for ( USize LaneIndex = 0; LaneIndex < 4; ++LaneIndex )
        {
            LUMEN_CHECK_EQ( NeonLanes[LaneIndex], GenericLanes[LaneIndex] );
        }
        LUMEN_CHECK_EQ( NeonLeft.HorizontalSum(), GenericLeft.HorizontalSum() );
        LUMEN_CHECK_EQ( NeonLeft.ShuffleYZX().HorizontalSum(), GenericLeft.ShuffleYZX().HorizontalSum() );
    }

    LUMEN_TEST( NeonMatrixDirect, MatrixMulAndScalarMul4x4 )
    {
        ExerciseDirectMatrixMul();
        ExerciseDirectMatrixScalarMul();
    }
#endif

#if not defined( LUMEN_SIMD_SSE ) and not defined( LUMEN_SIMD_NEON )
    /** On the generic backend FSimdFloat is the generic register itself. */
    static_assert( Concepts::CIsSame<Maths::SIMD::FSimdFloat, Maths::SIMD::FGenericFloat32x4> );
#endif

} // namespace

} // namespace Lumen
