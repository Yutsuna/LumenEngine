/**
 * @file BitCastTests.cpp
 * @brief Contract tests for the BitCast bitwise reinterpretation helper.
 */

#include <Templates/Array.hpp>
#include <Templates/BitCast.hpp>
#include <Tests/UnitTest.hpp>

namespace Lumen
{

namespace
{

    struct FNonTriviallyCopyable final
    {
        Float32 Value = 0.0F;

        ~FNonTriviallyCopyable ()
        {
            /* */
        }
    };

    template <typename TTo, typename TFrom>
    concept CHasBitCast = requires( TFrom Value ) { BitCast<TTo>( Value ); };

    static_assert( CHasBitCast<UInt32, Float32> );
    static_assert( CHasBitCast<Float32, UInt32> );
    static_assert( CHasBitCast<UInt64, Float64> );
    static_assert( CHasBitCast<TArray<UInt32, 4ULL>, TArray<Float32, 4ULL>> );
    static_assert( !CHasBitCast<UInt64, Float32> );
    static_assert( !CHasBitCast<UInt32, UInt64> );
    static_assert( !CHasBitCast<UInt32, FNonTriviallyCopyable> );
    static_assert( !CHasBitCast<FNonTriviallyCopyable, FNonTriviallyCopyable> );

    static_assert( BitCast<UInt32>( 1.0F ) == 0x3F800000U );
    static_assert( BitCast<Float64>( 0x3FF0000000000000ULL ) == 1.0 );
    static_assert( noexcept( BitCast<UInt32>( 1.0F ) ) );

} // namespace

LUMEN_TEST( BitCast, Float32ToBitsPreservesExactPattern )
{
    LUMEN_CHECK_EQ( BitCast<UInt32>( 0.0F ), 0x00000000U );
    LUMEN_CHECK_EQ( BitCast<UInt32>( -0.0F ), 0x80000000U );
    LUMEN_CHECK_EQ( BitCast<UInt32>( 1.0F ), 0x3F800000U );
    LUMEN_CHECK_EQ( BitCast<UInt32>( -2.5F ), 0xC0200000U );
}

LUMEN_TEST( BitCast, BitsToFloat32RestoresExactValue )
{
    LUMEN_CHECK_EQ( BitCast<Float32>( 0x3F800000U ), 1.0F );
    LUMEN_CHECK_EQ( BitCast<Float32>( 0xC0200000U ), -2.5F );
    LUMEN_CHECK_EQ( BitCast<UInt32>( BitCast<Float32>( 0x7F800001U ) ), 0x7F800001U );
}

LUMEN_TEST( BitCast, Float64BitPattern )
{
    LUMEN_CHECK_EQ( BitCast<UInt64>( 1.0 ), 0x3FF0000000000000ULL );
    LUMEN_CHECK_EQ( BitCast<UInt64>( -2.5 ), 0xC004000000000000ULL );
    LUMEN_CHECK_EQ( BitCast<Float64>( 0x3FF0000000000000ULL ), 1.0 );
}

LUMEN_TEST( BitCast, SignedUnsignedSameSize )
{
    LUMEN_CHECK_EQ( BitCast<UInt32>( Int32{ -1 } ), 0xFFFFFFFFU );
    LUMEN_CHECK_EQ( BitCast<Int32>( 0xFFFFFFFFU ), Int32{ -1 } );
    LUMEN_CHECK_EQ( BitCast<Int64>( 0xFFFFFFFFFFFFFFFFULL ), Int64{ -1 } );
}

LUMEN_TEST( BitCast, IdentityCopy )
{
    LUMEN_CHECK_EQ( BitCast<Float32>( 1.5F ), 1.5F );
    LUMEN_CHECK_EQ( BitCast<UInt32>( 0xDEADBEEFU ), 0xDEADBEEFU );
}

LUMEN_TEST( BitCast, ArrayRoundTripPreservesEveryLane )
{
    const TArray<Float32, 4ULL> Source{ 1.0F, -2.5F, 0.0F, -0.0F };
    const TArray<UInt32, 4ULL> Words = BitCast<TArray<UInt32, 4ULL>>( Source );

    LUMEN_CHECK_EQ( Words[0], 0x3F800000U );
    LUMEN_CHECK_EQ( Words[1], 0xC0200000U );
    LUMEN_CHECK_EQ( Words[2], 0x00000000U );
    LUMEN_CHECK_EQ( Words[3], 0x80000000U );
    const TArray<Float32, 4ULL> RoundTripped = BitCast<TArray<Float32, 4ULL>>( Words );
    LUMEN_CHECK( RoundTripped == Source );
}

LUMEN_TEST( BitCast, ConstexprEvaluation )
{
    static_assert( BitCast<UInt32>( -2.5F ) == 0xC0200000U );
    static_assert( BitCast<Float32>( 0x3F800000U ) == 1.0F );
    static_assert( BitCast<UInt64>( -2.5 ) == 0xC004000000000000ULL );
    LUMEN_CHECK_EQ( BitCast<UInt32>( 1.0F ), 0x3F800000U );
}

} // namespace Lumen
