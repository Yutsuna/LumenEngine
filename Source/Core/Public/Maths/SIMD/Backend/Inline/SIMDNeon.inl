/**
 * @file SIMDNeon.inl
 * @brief Implementation of Neon utilities for mathematical operations.
 */

#pragma once

#include <Maths/SIMD/Backend/SIMDNeon.hpp>

#if defined( LUMEN_ARCH_ARM64 )

inline Lumen::Maths::SIMD::FNeonFloat32x4::FNeonFloat32x4 () noexcept : Internal( vdupq_n_f32( 0.0F ) )
{
    /**
     *
     */
}

inline Lumen::Maths::SIMD::FNeonFloat32x4::FNeonFloat32x4 ( const float32x4_t InInternal ) noexcept : Internal( InInternal )
{
    /**
     *
     */
}

inline Lumen::Maths::SIMD::FNeonFloat32x4 Lumen::Maths::SIMD::FNeonFloat32x4::Load ( const Float32 *const InAddress ) noexcept
{
    return FNeonFloat32x4( vld1q_f32( InAddress ) );
}

inline void Lumen::Maths::SIMD::FNeonFloat32x4::Store ( Float32 *const OutAddress ) const noexcept
{
    vst1q_f32( OutAddress, Internal );
}

/* */

inline Lumen::Maths::SIMD::FNeonFloat32x4
Lumen::Maths::SIMD::FNeonFloat32x4::LoadUnaligned ( const Float32 *const InAddress ) noexcept
{
    return FNeonFloat32x4( vld1q_f32( InAddress ) );
}

/* */

inline void Lumen::Maths::SIMD::FNeonFloat32x4::StoreUnaligned ( Float32 *const OutAddress ) const noexcept
{
    vst1q_f32( OutAddress, Internal );
}

/* */

inline Lumen::Maths::SIMD::FNeonFloat32x4 Lumen::Maths::SIMD::FNeonFloat32x4::FromScalars ( const Float32 InX,
                                                                                            const Float32 InY,
                                                                                            const Float32 InZ,
                                                                                            const Float32 InW ) noexcept
{
    float32x4_t Lanes = vdupq_n_f32( InX );
    Lanes             = vsetq_lane_f32( InY, Lanes, 1 );
    Lanes             = vsetq_lane_f32( InZ, Lanes, 2 );
    Lanes             = vsetq_lane_f32( InW, Lanes, 3 );
    return FNeonFloat32x4( Lanes );
}

/* */

inline Lumen::Maths::SIMD::FNeonFloat32x4 Lumen::Maths::SIMD::FNeonFloat32x4::Broadcast ( const Float32 InValue ) noexcept
{
    return FNeonFloat32x4( vdupq_n_f32( InValue ) );
}

/* */

inline Lumen::Maths::SIMD::FNeonFloat32x4 Lumen::Maths::SIMD::FNeonFloat32x4::Add ( const FNeonFloat32x4 &InOther ) const noexcept
{
    return FNeonFloat32x4( vaddq_f32( Internal, InOther.Internal ) );
}

/* */

inline Lumen::Maths::SIMD::FNeonFloat32x4 Lumen::Maths::SIMD::FNeonFloat32x4::Sub ( const FNeonFloat32x4 &InOther ) const noexcept
{
    return FNeonFloat32x4( vsubq_f32( Internal, InOther.Internal ) );
}

/* */

inline Lumen::Maths::SIMD::FNeonFloat32x4 Lumen::Maths::SIMD::FNeonFloat32x4::Mul ( const FNeonFloat32x4 &InOther ) const noexcept
{
    return FNeonFloat32x4( vmulq_f32( Internal, InOther.Internal ) );
}

/* */

inline Lumen::Maths::SIMD::FNeonFloat32x4 Lumen::Maths::SIMD::FNeonFloat32x4::Div ( const FNeonFloat32x4 &InOther ) const noexcept
{
    return FNeonFloat32x4( vdivq_f32( Internal, InOther.Internal ) );
}

/* */

inline Lumen::Maths::SIMD::FNeonFloat32x4 Lumen::Maths::SIMD::FNeonFloat32x4::Min ( const FNeonFloat32x4 &InOther ) const noexcept
{
    return FNeonFloat32x4( vminq_f32( Internal, InOther.Internal ) );
}

/* */

inline Lumen::Maths::SIMD::FNeonFloat32x4 Lumen::Maths::SIMD::FNeonFloat32x4::Max ( const FNeonFloat32x4 &InOther ) const noexcept
{
    return FNeonFloat32x4( vmaxq_f32( Internal, InOther.Internal ) );
}

/* */

inline Lumen::Maths::SIMD::FNeonFloat32x4 Lumen::Maths::SIMD::FNeonFloat32x4::Negate () const noexcept
{
    return FNeonFloat32x4( vnegq_f32( Internal ) );
}

/* */

inline Lumen::Float32 Lumen::Maths::SIMD::FNeonFloat32x4::HorizontalSum () const noexcept
{
    const float32x2_t PairSums = vadd_f32( vget_low_f32( Internal ), vget_high_f32( Internal ) );
    return vget_lane_f32( vpadd_f32( PairSums, PairSums ), 0 );
}

/* */

inline Lumen::Maths::SIMD::FNeonFloat32x4 Lumen::Maths::SIMD::FNeonFloat32x4::ShuffleYZX () const noexcept
{
    float32x4_t Lanes = Internal;
    Lanes             = vsetq_lane_f32( vgetq_lane_f32( Internal, 1 ), Lanes, 0 );
    Lanes             = vsetq_lane_f32( vgetq_lane_f32( Internal, 2 ), Lanes, 1 );
    Lanes             = vsetq_lane_f32( vgetq_lane_f32( Internal, 0 ), Lanes, 2 );
    return FNeonFloat32x4( Lanes );
}

/* */

inline Lumen::Maths::SIMD::FNeonFloat32x4 Lumen::Maths::SIMD::FNeonFloat32x4::ShuffleZXY () const noexcept
{
    float32x4_t Lanes = Internal;
    Lanes             = vsetq_lane_f32( vgetq_lane_f32( Internal, 2 ), Lanes, 0 );
    Lanes             = vsetq_lane_f32( vgetq_lane_f32( Internal, 0 ), Lanes, 1 );
    Lanes             = vsetq_lane_f32( vgetq_lane_f32( Internal, 1 ), Lanes, 2 );
    return FNeonFloat32x4( Lanes );
}

#endif
