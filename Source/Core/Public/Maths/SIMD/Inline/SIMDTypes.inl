/**
 * @file SIMDTypes.inl
 * @brief Implementation of the generic (scalar) SIMD utilities.
 */

#pragma once

#include <Maths/SIMD/SIMDTypes.hpp>

/**
 * Public
 */

inline Lumen::Maths::SIMD::FGenericFloat32x4
Lumen::Maths::SIMD::FGenericFloat32x4::Load ( const Float32 *const InAddress ) noexcept
{
    return LoadUnaligned( InAddress );
}

/* */

inline void Lumen::Maths::SIMD::FGenericFloat32x4::Store ( Float32 *const OutAddress ) const noexcept
{
    StoreUnaligned( OutAddress );
}

/* */

inline Lumen::Maths::SIMD::FGenericFloat32x4
Lumen::Maths::SIMD::FGenericFloat32x4::LoadUnaligned ( const Float32 *const InAddress ) noexcept
{
    FGenericFloat32x4 Result;
    for ( USize LaneIndex = 0ULL; LaneIndex < 4ULL; ++LaneIndex )
    {
        Result.Data[LaneIndex] = InAddress[LaneIndex];
    }
    return Result;
}

/* */

inline void Lumen::Maths::SIMD::FGenericFloat32x4::StoreUnaligned ( Float32 *const OutAddress ) const noexcept
{
    for ( USize LaneIndex = 0ULL; LaneIndex < 4ULL; ++LaneIndex )
    {
        OutAddress[LaneIndex] = Data[LaneIndex];
    }
}

/* */

inline Lumen::Maths::SIMD::FGenericFloat32x4 Lumen::Maths::SIMD::FGenericFloat32x4::FromScalars ( const Float32 InX,
                                                                                                  const Float32 InY,
                                                                                                  const Float32 InZ,
                                                                                                  const Float32 InW ) noexcept
{
    return FGenericFloat32x4{ .Data = { InX, InY, InZ, InW } };
}

/* */

inline Lumen::Maths::SIMD::FGenericFloat32x4 Lumen::Maths::SIMD::FGenericFloat32x4::Broadcast ( const Float32 InValue ) noexcept
{
    return FGenericFloat32x4{ .Data = { InValue, InValue, InValue, InValue } };
}

/* */

inline Lumen::Maths::SIMD::FGenericFloat32x4
Lumen::Maths::SIMD::FGenericFloat32x4::Add ( const FGenericFloat32x4 &InOther ) const noexcept
{
    FGenericFloat32x4 Result;
    for ( USize LaneIndex = 0ULL; LaneIndex < 4ULL; ++LaneIndex )
    {
        Result.Data[LaneIndex] = Data[LaneIndex] + InOther.Data[LaneIndex];
    }
    return Result;
}

/* */

inline Lumen::Maths::SIMD::FGenericFloat32x4
Lumen::Maths::SIMD::FGenericFloat32x4::Sub ( const FGenericFloat32x4 &InOther ) const noexcept
{
    FGenericFloat32x4 Result;
    for ( USize LaneIndex = 0ULL; LaneIndex < 4ULL; ++LaneIndex )
    {
        Result.Data[LaneIndex] = Data[LaneIndex] - InOther.Data[LaneIndex];
    }
    return Result;
}

/* */

inline Lumen::Maths::SIMD::FGenericFloat32x4
Lumen::Maths::SIMD::FGenericFloat32x4::Mul ( const FGenericFloat32x4 &InOther ) const noexcept
{
    FGenericFloat32x4 Result;
    for ( USize LaneIndex = 0ULL; LaneIndex < 4ULL; ++LaneIndex )
    {
        Result.Data[LaneIndex] = Data[LaneIndex] * InOther.Data[LaneIndex];
    }
    return Result;
}

/* */

inline Lumen::Maths::SIMD::FGenericFloat32x4
Lumen::Maths::SIMD::FGenericFloat32x4::Div ( const FGenericFloat32x4 &InOther ) const noexcept
{
    FGenericFloat32x4 Result;
    for ( USize LaneIndex = 0ULL; LaneIndex < 4ULL; ++LaneIndex )
    {
        Result.Data[LaneIndex] = Data[LaneIndex] / InOther.Data[LaneIndex];
    }
    return Result;
}

/* */

inline Lumen::Maths::SIMD::FGenericFloat32x4
Lumen::Maths::SIMD::FGenericFloat32x4::Min ( const FGenericFloat32x4 &InOther ) const noexcept
{
    FGenericFloat32x4 Result;
    for ( USize LaneIndex = 0ULL; LaneIndex < 4ULL; ++LaneIndex )
    {
        Result.Data[LaneIndex] = InOther.Data[LaneIndex] < Data[LaneIndex] ? InOther.Data[LaneIndex] : Data[LaneIndex];
    }
    return Result;
}

/* */

inline Lumen::Maths::SIMD::FGenericFloat32x4
Lumen::Maths::SIMD::FGenericFloat32x4::Max ( const FGenericFloat32x4 &InOther ) const noexcept
{
    FGenericFloat32x4 Result;
    for ( USize LaneIndex = 0ULL; LaneIndex < 4ULL; ++LaneIndex )
    {
        Result.Data[LaneIndex] = Data[LaneIndex] < InOther.Data[LaneIndex] ? InOther.Data[LaneIndex] : Data[LaneIndex];
    }
    return Result;
}

/* */

inline Lumen::Maths::SIMD::FGenericFloat32x4 Lumen::Maths::SIMD::FGenericFloat32x4::Negate () const noexcept
{
    FGenericFloat32x4 Result;
    for ( USize LaneIndex = 0ULL; LaneIndex < 4ULL; ++LaneIndex )
    {
        Result.Data[LaneIndex] = -Data[LaneIndex];
    }
    return Result;
}

/* */

inline Lumen::Float32 Lumen::Maths::SIMD::FGenericFloat32x4::HorizontalSum () const noexcept
{
    return ( Data[0] + Data[2] ) + ( Data[1] + Data[3] );
}

/* */

inline Lumen::Maths::SIMD::FGenericFloat32x4 Lumen::Maths::SIMD::FGenericFloat32x4::ShuffleYZX () const noexcept
{
    return FGenericFloat32x4{ .Data = { Data[1], Data[2], Data[0], Data[3] } };
}

/* */

inline Lumen::Maths::SIMD::FGenericFloat32x4 Lumen::Maths::SIMD::FGenericFloat32x4::ShuffleZXY () const noexcept
{
    return FGenericFloat32x4{ .Data = { Data[2], Data[0], Data[1], Data[3] } };
}
