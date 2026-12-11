/**
 * @file SIMDTypes.hpp
 * @brief Declaration of SIMD types and utilities for mathematical operations.
 */

#pragma once

#include <Concepts/SameAs.hpp>
#include <Core/CoreTypes.hpp>

namespace Lumen
{

namespace Maths
{

    namespace SIMD
    {

        namespace Concepts
        {

            template <typename Type>
            concept CSIMDType = ::Lumen::Concepts::CSameAs<Type, Float32> or ::Lumen::Concepts::CSameAs<Type, Int32>;

        } // namespace Concepts

        /**
         * @struct TSimdRegister
         * @brief A struct representing a SIMD register for a 128-bit vector (4x32 bits)
         * @tparam Type The type of the SIMD register.
         */
        template <typename Type> struct alignas( 16 ) TSimdRegister
        {
            using ValueType = Type;
        };

        using FSimdRegisterF32 = TSimdRegister<Float32>;
        using FSimdRegisterI32 = TSimdRegister<Int32>;

        /**
         * @struct FGenericFloat32x4
         * @brief Fallback structure for platforms without native SIMD support.
         */
        struct alignas( 16 ) FGenericFloat32x4 final : public TSimdRegister<Float32>
        {
            /** Zero-initialized like the SSE/NEON backends: a default-constructed register holds four zero lanes on every
             * platform. */
            Float32 Data[4]{};

            /**
             * @brief Loads 4 contiguous Float32 values from memory. No alignment requirement on the generic backend.
             * @param InAddress A pointer to the first Float32 value in memory to load.
             * @return An FGenericFloat32x4 register containing the loaded values.
             */
            static FGenericFloat32x4 Load ( const Float32 *const InAddress ) noexcept;

            /**
             * @brief Stores the values in an FGenericFloat32x4 register into memory. No alignment requirement on the generic
             * backend.
             * @param OutAddress A pointer to the location in memory where the values should be stored.
             */
            void Store ( Float32 *const OutAddress ) const noexcept;

            /**
             * @brief Loads 4 contiguous Float32 values from unaligned memory.
             * @param InAddress A pointer to the first Float32 value in memory to load. No alignment requirement.
             * @return An FGenericFloat32x4 register containing the loaded values.
             */
            static FGenericFloat32x4 LoadUnaligned ( const Float32 *const InAddress ) noexcept;

            /**
             * @brief Stores the values in an FGenericFloat32x4 register into unaligned memory.
             * @param OutAddress A pointer to the location in memory where the values should be stored. No alignment requirement.
             */
            void StoreUnaligned ( Float32 *const OutAddress ) const noexcept;

            /**
             * @brief Builds an FGenericFloat32x4 register from four scalar components.
             * @param InX The first lane, InY The second lane, InZ The third lane, InW The fourth lane.
             * @return An FGenericFloat32x4 register holding (InX, InY, InZ, InW).
             */
            static FGenericFloat32x4
            FromScalars ( const Float32 InX, const Float32 InY, const Float32 InZ, const Float32 InW ) noexcept;

            /**
             * @brief Broadcasts one scalar value to all four lanes.
             * @param InValue The value replicated into every lane.
             * @return An FGenericFloat32x4 register holding (InValue, InValue, InValue, InValue).
             */
            static FGenericFloat32x4 Broadcast ( const Float32 InValue ) noexcept;

            /**
             * @param InOther The right operand register.
             * @return Lane-wise sum of this register and InOther.
             */
            [[nodiscard]] FGenericFloat32x4 Add ( const FGenericFloat32x4 &InOther ) const noexcept;

            /**
             * @param InOther The right operand register.
             * @return Lane-wise difference of this register and InOther.
             */
            [[nodiscard]] FGenericFloat32x4 Sub ( const FGenericFloat32x4 &InOther ) const noexcept;

            /**
             * @param InOther The right operand register.
             * @return Lane-wise product of this register and InOther.
             */
            [[nodiscard]] FGenericFloat32x4 Mul ( const FGenericFloat32x4 &InOther ) const noexcept;

            /**
             * @param InOther The right operand register.
             * @return Lane-wise quotient of this register by InOther.
             */
            [[nodiscard]] FGenericFloat32x4 Div ( const FGenericFloat32x4 &InOther ) const noexcept;

            /**
             * @param InOther The right operand register.
             * @return Lane-wise minimum of this register and InOther.
             */
            [[nodiscard]] FGenericFloat32x4 Min ( const FGenericFloat32x4 &InOther ) const noexcept;

            /**
             * @param InOther The right operand register.
             * @return Lane-wise maximum of this register and InOther.
             */
            [[nodiscard]] FGenericFloat32x4 Max ( const FGenericFloat32x4 &InOther ) const noexcept;

            /** @return Lane-wise negation of this register. */
            [[nodiscard]] FGenericFloat32x4 Negate () const noexcept;

            /** @return Sum of the four lanes, grouped pairwise as ((lane0 + lane2) + (lane1 + lane3)) on every backend. */
            [[nodiscard]] Float32 HorizontalSum () const noexcept;

            /** @return Register whose lanes are (lane1, lane2, lane0, lane3) of this register. */
            [[nodiscard]] FGenericFloat32x4 ShuffleYZX () const noexcept;

            /** @return Register whose lanes are (lane2, lane0, lane1, lane3) of this register. */
            [[nodiscard]] FGenericFloat32x4 ShuffleZXY () const noexcept;
        };

    } // namespace SIMD

} // namespace Maths

} // namespace Lumen

#include "Inline/SIMDTypes.inl"
