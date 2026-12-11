/**
 * @file SIMDSSE.hpp
 * @brief Declaration of SSE utilities for mathematical operations.
 */

#pragma once

#include <Core/CoreDefinitions.hpp>

#if defined( LUMEN_ARCH_X64 ) or defined( LUMEN_ARCH_X86 )
    #include <CoreExport.hpp>
    #include <Maths/SIMD/SIMDTypes.hpp>

    #include <immintrin.h>

namespace Lumen
{

namespace Maths
{

    namespace SIMD
    {

        struct alignas( 16 ) FSSEFloat32x4 final : public TSimdRegister<Float32>
        {
        public:

            FSSEFloat32x4 () noexcept;
            explicit FSSEFloat32x4 ( const __m128 InInternal ) noexcept;

        public:

            /**
             * @brief Loads 4 contiguous Float32 values from memory into an FSSEFloat32x4 register.
             * @param InAddress A pointer to the first Float32 value in memory to load. Must be 16-byte aligned.
             * @return An FSSEFloat32x4 register containing the loaded values.
             */
            static FSSEFloat32x4 Load ( const Float32 *const InAddress ) noexcept;

            /**
             * @brief Loads 4 contiguous Float32 values from unaligned memory into an FSSEFloat32x4 register.
             * @param InAddress A pointer to the first Float32 value in memory to load. No alignment requirement.
             * @return An FSSEFloat32x4 register containing the loaded values.
             */
            static FSSEFloat32x4 LoadUnaligned ( const Float32 *const InAddress ) noexcept;

            /**
             * @brief Stores the values in an FSSEFloat32x4 register into memory.
             * @param OutAddress A pointer to the location in memory where the values should be stored. Must be 16-byte aligned.
             */
            void Store ( Float32 *const OutAddress ) const noexcept;

            /**
             * @brief Stores the values in an FSSEFloat32x4 register into unaligned memory.
             * @param OutAddress A pointer to the location in memory where the values should be stored. No alignment requirement.
             */
            void StoreUnaligned ( Float32 *const OutAddress ) const noexcept;

            /**
             * @brief Builds an FSSEFloat32x4 register from four scalar components.
             * @param InX The first lane, InY The second lane, InZ The third lane, InW The fourth lane.
             * @return An FSSEFloat32x4 register holding (InX, InY, InZ, InW).
             */
            static FSSEFloat32x4
            FromScalars ( const Float32 InX, const Float32 InY, const Float32 InZ, const Float32 InW ) noexcept;

            /**
             * @brief Broadcasts one scalar value to all four lanes.
             * @param InValue The value replicated into every lane.
             * @return An FSSEFloat32x4 register holding (InValue, InValue, InValue, InValue).
             */
            static FSSEFloat32x4 Broadcast ( const Float32 InValue ) noexcept;

            /**
             * @param InOther The right operand register.
             * @return Lane-wise sum of this register and InOther.
             */
            [[nodiscard]] FSSEFloat32x4 Add ( const FSSEFloat32x4 &InOther ) const noexcept;

            /**
             * @param InOther The right operand register.
             * @return Lane-wise difference of this register and InOther.
             */
            [[nodiscard]] FSSEFloat32x4 Sub ( const FSSEFloat32x4 &InOther ) const noexcept;

            /**
             * @param InOther The right operand register.
             * @return Lane-wise product of this register and InOther.
             */
            [[nodiscard]] FSSEFloat32x4 Mul ( const FSSEFloat32x4 &InOther ) const noexcept;

            /**
             * @param InOther The right operand register.
             * @return Lane-wise quotient of this register by InOther.
             */
            [[nodiscard]] FSSEFloat32x4 Div ( const FSSEFloat32x4 &InOther ) const noexcept;

            /**
             * @param InOther The right operand register.
             * @return Lane-wise minimum of this register and InOther.
             */
            [[nodiscard]] FSSEFloat32x4 Min ( const FSSEFloat32x4 &InOther ) const noexcept;

            /**
             * @param InOther The right operand register.
             * @return Lane-wise maximum of this register and InOther.
             */
            [[nodiscard]] FSSEFloat32x4 Max ( const FSSEFloat32x4 &InOther ) const noexcept;

            /** @return Lane-wise negation of this register. */
            [[nodiscard]] FSSEFloat32x4 Negate () const noexcept;

            /** @return Sum of the four lanes, grouped pairwise as ((lane0 + lane2) + (lane1 + lane3)) on every backend. */
            [[nodiscard]] Float32 HorizontalSum () const noexcept;

            /** @return Register whose lanes are (lane1, lane2, lane0, lane3) of this register. */
            [[nodiscard]] FSSEFloat32x4 ShuffleYZX () const noexcept;

            /** @return Register whose lanes are (lane2, lane0, lane1, lane3) of this register. */
            [[nodiscard]] FSSEFloat32x4 ShuffleZXY () const noexcept;

        private:

            __m128 Internal;
        };

        /**
         * @brief Multiplies two 4x4 column-major matrices A and B, storing the result in Out.
         * @param InLeft A pointer to the first element of the first 4x4 matrix (16 Float32 values, 16-byte aligned).
         * @param InRight A pointer to the first element of the second 4x4 matrix (16 Float32 values, 16-byte aligned).
         * @param OutResult A pointer to the output 4x4 matrix (16 Float32 values, 16-byte aligned).
         */
        CORE_EXPORT void MatrixMul4x4 ( const Float32 *InLeft, const Float32 *InRight, Float32 *OutResult ) noexcept;

        /**
         * @brief Multiplies a 4x4 column-major matrix by a scalar, storing the result in Out.
         * @param InMatrix A pointer to the first element of the 4x4 matrix (16 Float32 values, 16-byte aligned).
         * @param Scalar The scalar value to multiply by.
         * @param OutResult A pointer to the output 4x4 matrix (16 Float32 values, 16-byte aligned).
         */
        CORE_EXPORT void MatrixScalarMul4x4 ( const Float32 *InMatrix, const Float32 Scalar, Float32 *OutResult ) noexcept;

    } // namespace SIMD

} // namespace Maths

} // namespace Lumen

    #include "Inline/SIMDSSE.inl"

#else
    #if not defined( LUMEN_CLANG_TIDY )
        #error "SIMDSSE.hpp should only be included on x86 platforms with SSE support."
    #endif
#endif
