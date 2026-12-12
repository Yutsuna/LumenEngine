/**
 * @file PathTracingBvhKeys.inl
 * @brief Inline implementation of the BVH normal deduplication keys.
 */

#pragma once

#include <Renderer/PathTracing/Bvh/PathTracingBvhKeys.hpp>

#include <Maths/Scalar.hpp>
#include <Templates/BitCast.hpp>

/**
 * Public
 */

inline Lumen::PathTracing::FPTBvhNormalKey Lumen::PathTracing::FPTBvhNormalKey::Make ( const Maths::FVec3f &InPosition,
                                                                                       const Maths::FVec3f &InNormal ) noexcept
{
    return FPTBvhNormalKey{
        .Bits =
            {
                Maths::CanonicalFloatBits( InPosition.X ),
                Maths::CanonicalFloatBits( InPosition.Y ),
                Maths::CanonicalFloatBits( InPosition.Z ),
                Maths::CanonicalFloatBits( InNormal.X ),
                Maths::CanonicalFloatBits( InNormal.Y ),
                Maths::CanonicalFloatBits( InNormal.Z ),
            },
    };
}

/* */

inline Lumen::Maths::FVec3f Lumen::PathTracing::FPTBvhNormalKey::ToNormal () const noexcept
{
    return Maths::FVec3f{
        BitCast<Float32>( Bits[3] ),
        BitCast<Float32>( Bits[4] ),
        BitCast<Float32>( Bits[5] ),
    };
}
