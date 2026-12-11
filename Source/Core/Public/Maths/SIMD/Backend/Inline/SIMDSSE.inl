/**
 * @file SIMDSSE.inl
 * @brief Implementation of SSE utilities for mathematical operations.
 */

#pragma once

#include <Maths/SIMD/Backend/SIMDSSE.hpp>

#if defined( LUMEN_ARCH_X64 ) or defined( LUMEN_ARCH_X86 )

inline Lumen::Maths::SIMD::FSSEFloat32x4::FSSEFloat32x4 () noexcept : Internal( _mm_setzero_ps() )
{
    /**
     *
     */
}

inline Lumen::Maths::SIMD::FSSEFloat32x4::FSSEFloat32x4 ( const __m128 InInternal ) noexcept : Internal( InInternal )
{
    /**
     *
     */
}

inline Lumen::Maths::SIMD::FSSEFloat32x4 Lumen::Maths::SIMD::FSSEFloat32x4::Load ( const Float32 *const InAddress ) noexcept
{
    LUMEN_ASSERT( ( reinterpret_cast<UPtr>( InAddress ) & 15 ) == 0 );
    [[assume( ( reinterpret_cast<UPtr>( InAddress ) & 15 ) == 0 )]];
    return FSSEFloat32x4( _mm_load_ps( InAddress ) );
}

inline void Lumen::Maths::SIMD::FSSEFloat32x4::Store ( Float32 *const OutAddress ) const noexcept
{
    LUMEN_ASSERT( ( reinterpret_cast<UPtr>( OutAddress ) & 15 ) == 0 );
    [[assume( ( reinterpret_cast<UPtr>( OutAddress ) & 15 ) == 0 )]];
    _mm_store_ps( OutAddress, Internal );
}

/* */

inline Lumen::Maths::SIMD::FSSEFloat32x4
Lumen::Maths::SIMD::FSSEFloat32x4::LoadUnaligned ( const Float32 *const InAddress ) noexcept
{
    return FSSEFloat32x4( _mm_loadu_ps( InAddress ) );
}

/* */

inline void Lumen::Maths::SIMD::FSSEFloat32x4::StoreUnaligned ( Float32 *const OutAddress ) const noexcept
{
    _mm_storeu_ps( OutAddress, Internal );
}

/* */

inline Lumen::Maths::SIMD::FSSEFloat32x4 Lumen::Maths::SIMD::FSSEFloat32x4::FromScalars ( const Float32 InX,
                                                                                          const Float32 InY,
                                                                                          const Float32 InZ,
                                                                                          const Float32 InW ) noexcept
{
    return FSSEFloat32x4( _mm_set_ps( InW, InZ, InY, InX ) );
}

/* */

inline Lumen::Maths::SIMD::FSSEFloat32x4 Lumen::Maths::SIMD::FSSEFloat32x4::Broadcast ( const Float32 InValue ) noexcept
{
    return FSSEFloat32x4( _mm_set1_ps( InValue ) );
}

/* */

inline Lumen::Maths::SIMD::FSSEFloat32x4 Lumen::Maths::SIMD::FSSEFloat32x4::Add ( const FSSEFloat32x4 &InOther ) const noexcept
{
    return FSSEFloat32x4( _mm_add_ps( Internal, InOther.Internal ) );
}

/* */

inline Lumen::Maths::SIMD::FSSEFloat32x4 Lumen::Maths::SIMD::FSSEFloat32x4::Sub ( const FSSEFloat32x4 &InOther ) const noexcept
{
    return FSSEFloat32x4( _mm_sub_ps( Internal, InOther.Internal ) );
}

/* */

inline Lumen::Maths::SIMD::FSSEFloat32x4 Lumen::Maths::SIMD::FSSEFloat32x4::Mul ( const FSSEFloat32x4 &InOther ) const noexcept
{
    return FSSEFloat32x4( _mm_mul_ps( Internal, InOther.Internal ) );
}

/* */

inline Lumen::Maths::SIMD::FSSEFloat32x4 Lumen::Maths::SIMD::FSSEFloat32x4::Div ( const FSSEFloat32x4 &InOther ) const noexcept
{
    return FSSEFloat32x4( _mm_div_ps( Internal, InOther.Internal ) );
}

/* */

inline Lumen::Maths::SIMD::FSSEFloat32x4 Lumen::Maths::SIMD::FSSEFloat32x4::Min ( const FSSEFloat32x4 &InOther ) const noexcept
{
    return FSSEFloat32x4( _mm_min_ps( Internal, InOther.Internal ) );
}

/* */

inline Lumen::Maths::SIMD::FSSEFloat32x4 Lumen::Maths::SIMD::FSSEFloat32x4::Max ( const FSSEFloat32x4 &InOther ) const noexcept
{
    return FSSEFloat32x4( _mm_max_ps( Internal, InOther.Internal ) );
}

/* */

inline Lumen::Maths::SIMD::FSSEFloat32x4 Lumen::Maths::SIMD::FSSEFloat32x4::Negate () const noexcept
{
    return FSSEFloat32x4( _mm_xor_ps( Internal, _mm_castsi128_ps( _mm_set1_epi32( static_cast<Int32>( 0x80000000U ) ) ) ) );
}

/* */

inline Lumen::Float32 Lumen::Maths::SIMD::FSSEFloat32x4::HorizontalSum () const noexcept
{
    const __m128 PairSums = _mm_add_ps( Internal, _mm_shuffle_ps( Internal, Internal, _MM_SHUFFLE( 1, 0, 3, 2 ) ) );
    const __m128 Total    = _mm_add_ps( PairSums, _mm_shuffle_ps( PairSums, PairSums, _MM_SHUFFLE( 1, 1, 1, 1 ) ) );
    return _mm_cvtss_f32( Total );
}

/* */

inline Lumen::Maths::SIMD::FSSEFloat32x4 Lumen::Maths::SIMD::FSSEFloat32x4::ShuffleYZX () const noexcept
{
    return FSSEFloat32x4( _mm_shuffle_ps( Internal, Internal, _MM_SHUFFLE( 3, 0, 2, 1 ) ) );
}

/* */

inline Lumen::Maths::SIMD::FSSEFloat32x4 Lumen::Maths::SIMD::FSSEFloat32x4::ShuffleZXY () const noexcept
{
    return FSSEFloat32x4( _mm_shuffle_ps( Internal, Internal, _MM_SHUFFLE( 3, 1, 0, 2 ) ) );
}

#endif
