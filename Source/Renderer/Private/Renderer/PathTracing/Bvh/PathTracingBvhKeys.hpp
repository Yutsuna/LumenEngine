/**
 * @file PathTracingBvhKeys.hpp
 * @brief Exact deduplication keys for BVH normal flattening.
 */

#pragma once

#include <Core/CoreTypes.hpp>

#include <Maths/Vec.hpp>
#include <Templates/Array.hpp>

namespace Lumen
{

namespace PathTracing
{

    /**
     * @struct FPTBvhNormalKey
     * @brief Exact key of one triangle corner: canonical bits of its position followed by its normal.
     * @details Negative zero is normalized to positive zero (Maths::CanonicalFloatBits) so that -0 and
     *          +0 corners deduplicate together, while every other value keeps its exact bits. The
     *          lexicographic ordering of Bits is the order the normal deduplication sort relies on.
     */
    struct FPTBvhNormalKey final
    {
        TArray<UInt32, 6ULL> Bits{};

        Bool operator==( const FPTBvhNormalKey &InOther ) const noexcept  = default;
        auto operator<=>( const FPTBvhNormalKey &InOther ) const noexcept = default;

        [[nodiscard]] static FPTBvhNormalKey Make ( const Maths::FVec3f &InPosition, const Maths::FVec3f &InNormal ) noexcept;
        [[nodiscard]] Maths::FVec3f ToNormal () const noexcept;
    };

    /**
     * @struct FPTBvhKeyedNormal
     * @brief One corner's normal key carried with its flat (triangle-major) index through the dedup sort.
     * @details The flat index must travel with the key: sorting keys alone would scramble every normal
     *          index the moment two corners differ. Ordering is (Key, FlatIndex), so equal keys keep a
     *          deterministic order instead of depending on the sort's tie handling.
     */
    struct FPTBvhKeyedNormal final
    {
        FPTBvhNormalKey Key{};
        UInt32 FlatIndex = 0U;

        auto operator<=>( const FPTBvhKeyedNormal &InOther ) const noexcept = default;
    };

    static_assert( sizeof( FPTBvhNormalKey ) == 24ULL );
    static_assert( sizeof( FPTBvhKeyedNormal ) == 28ULL );

} // namespace PathTracing

} // namespace Lumen

#include "Inline/PathTracingBvhKeys.inl"
