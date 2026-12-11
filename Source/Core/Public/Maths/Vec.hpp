/**
 * @file Vec.hpp
 * @brief Declaration of the Vec struct for mathematical vector operations.
 */

#pragma once

#include <Core/CoreDefinitions.hpp>
#include <Core/CoreTypes.hpp>

#include <Concepts/ConvertibleTo.hpp>
#include <Concepts/Numeric.hpp>

#include <Maths/SIMD/SIMD.hpp>

#include <CoreExport.hpp>

namespace Lumen
{

namespace Maths
{

    namespace Concepts
    {

        /** @brief Valid TVec instantiation: an arithmetic component type and a dimension in [1, 4]. */
        template <typename Type, USize Dimension>
        concept CVecDimension = Lumen::Concepts::CIsArithmetic<Type> and Dimension > 0 and Dimension <= 4;

    } // namespace Concepts

    /** Forward declaration so the Internal register helpers below can name TVec parameter types. */
    template <typename Type, USize Dimension>
        requires Concepts::CVecDimension<Type, Dimension>
    struct TVec;

    namespace Internal
    {

        template <typename Type, USize Dimension> struct TVecData
        {
            Type Data[Dimension];

            constexpr TVecData () noexcept : Data{}
            {
                /* */
            }

            template <typename... TArgs>
            constexpr explicit TVecData ( TArgs &&...Args ) noexcept : Data{ static_cast<Type>( Args )... }
            {
                /* */
            }
        };

#ifdef LUMEN_COMPILER_CLANG
    #pragma clang diagnostic push
    #pragma clang diagnostic ignored "-Wc11-extensions"
    #pragma clang diagnostic ignored "-Wgnu-anonymous-struct"
    #pragma clang diagnostic ignored "-Wnested-anon-types"

#elif defined( LUMEN_COMPILER_GCC )
    #pragma GCC diagnostic push
    #pragma GCC diagnostic ignored "-Wpedantic"

#endif

        template <typename Type> struct TVecData<Type, 2>
        {
            union
            {
                struct
                {
                    Type X, Y;
                };
                struct
                {
                    Type R, G;
                };
                struct
                {
                    Type S, T;
                };
                struct
                {
                    Type Width, Height;
                };
                Type Data[2];
            };

            constexpr TVecData () noexcept : Data{}
            {
                /* */
            }

            template <typename... TArgs>
            constexpr explicit TVecData ( TArgs &&...Args ) noexcept : Data{ static_cast<Type>( Args )... }
            {
                /* */
            }
        };

        template <typename Type> struct TVecData<Type, 3>
        {
            union
            {
                struct
                {
                    Type X, Y, Z;
                };
                struct
                {
                    Type R, G, B;
                };
                struct
                {
                    Type S, T, P;
                };
                struct
                {
                    Type Width, Height, Depth;
                };
                Type Data[3];
            };

            constexpr TVecData () noexcept : Data{}
            {
                /* */
            }

            template <typename... TArgs>
            constexpr explicit TVecData ( TArgs &&...Args ) noexcept : Data{ static_cast<Type>( Args )... }
            {
                /* */
            }
        };

        template <typename Type> struct TVecData<Type, 4>
        {
            union
            {
                struct
                {
                    Type X, Y, Z, W;
                };
                struct
                {
                    Type R, G, B, A;
                };
                struct
                {
                    Type S, T, P, Q;
                };
                Type Data[4];
            };

            constexpr TVecData () noexcept : Data{}
            {
                /* */
            }

            template <typename... TArgs>
            constexpr explicit TVecData ( TArgs &&...Args ) noexcept : Data{ static_cast<Type>( Args )... }
            {
                /* */
            }
        };

        /**
         * @brief SIMD-backed storage of TVec<Float32, 4>: the four lanes live in one 128-bit register.
         * @details The scalar views (X/Y/Z/W, Data) overlay the register memory, so component access
         *          keeps working unchanged. TVec<Float32, 3> deliberately keeps its packed 12-byte
         *          storage (GPU/VBO layouts depend on it) and lifts its operands into a register with
         *          a zero fourth lane inside the operations instead; see Inline/Vec.inl.
         */
        template <> struct TVecData<Float32, 4>
        {
            union
            {
                struct
                {
                    Float32 X, Y, Z, W;
                };
                struct
                {
                    Float32 R, G, B, A;
                };
                struct
                {
                    Float32 S, T, P, Q;
                };
                Float32 Data[4];
                SIMD::FSimdFloat Register;
            };

            constexpr TVecData () noexcept : Data{}
            {
                /* */
            }

            template <typename... TArgs>
            constexpr explicit TVecData ( TArgs &&...Args ) noexcept : Data{ static_cast<Float32>( Args )... }
            {
                /* */
            }
        };

        /** @brief Whether this vec instantiation computes through a SIMD register at runtime. */
        template <typename Type, USize Dimension>
        inline constexpr Bool HasSimdRegister = Lumen::Concepts::CSameAs<Type, Float32> and ( Dimension == 3 or Dimension == 4 );

        /** @brief Loads the four lanes of a 4-vector from its register-backed storage (definition in Inline/Vec.inl). */
        [[nodiscard]] inline SIMD::FSimdFloat LoadRegister ( const TVec<Float32, 4> &InVec ) noexcept;

        /** @brief Lifts a packed 3-vector into a register, zeroing the fourth lane (definition in Inline/Vec.inl). */
        [[nodiscard]] inline SIMD::FSimdFloat LoadRegister ( const TVec<Float32, 3> &InVec ) noexcept;

        /** @brief Stores a register into the register-backed storage of a 4-vector (definition in Inline/Vec.inl). */
        inline void StoreRegister ( TVec<Float32, 4> &OutVec, const SIMD::FSimdFloat &InRegister ) noexcept;

        /** @brief Stores the first three lanes of a register into a packed 3-vector; the fourth lane is discarded (definition in
         * Inline/Vec.inl). */
        inline void StoreRegister ( TVec<Float32, 3> &OutVec, const SIMD::FSimdFloat &InRegister ) noexcept;

        /** @brief Largest absolute component; the scale factor for overflow/underflow-safe length computations (definition in
         * Inline/Vec.inl). */
        template <typename Type, USize InDimension>
        [[nodiscard]] constexpr Type MaxAbsComponent ( const TVec<Type, InDimension> &InVec ) noexcept;

#ifdef LUMEN_COMPILER_CLANG
    #pragma clang diagnostic pop

#elif defined( LUMEN_COMPILER_GCC )
    #pragma GCC diagnostic pop

#endif

    } // namespace Internal

    template <typename Type, USize Dimension>
        requires Concepts::CVecDimension<Type, Dimension>
    struct CORE_EXPORT TVec : Internal::TVecData<Type, Dimension>
    {
        constexpr TVec () noexcept;

        /**
         * @brief Construct a Vec with all components set to the same value
         * @param Value The value to set all components to
         * @return A vector with all components set to Value
         * @details Explicit, so a scalar never silently converts to a vector (which would make `vec == 0.f`
         *          or `func(vec)` with a scalar argument compile by accident); direct-initialization keeps working.
         */
        constexpr explicit TVec ( const Type &Value ) noexcept;

        /**
         * @brief Construct a Vec by copying from another Vec of the same type and dimension
         * @param Other The Vec to copy from
         * @return A new Vec with the same component values as Other
         */
        constexpr TVec ( const TVec<Type, Dimension> &Other ) noexcept = default;

        constexpr TVec &operator=( const TVec &Other ) noexcept = default;
        constexpr TVec &operator=( TVec &&Other ) noexcept      = default;

        /**
         * @brief Construct a Vec by converting from another Vec of a different type but the same dimension
         * @param Other The Vec to convert from
         * @return A new Vec with component values converted from Other
         */
        template <typename OtherType> constexpr explicit TVec ( const TVec<OtherType, Dimension> &Other ) noexcept;

        template <typename... TArgs>
            requires( sizeof...( TArgs ) == Dimension and ( Lumen::Concepts::CConvertibleTo<TArgs, Type> and ... ) )
        constexpr TVec( TArgs &&...Args ) noexcept;

        /** Operators */

        constexpr Bool operator==( const TVec &Other ) const noexcept;
        constexpr Bool operator!=( const TVec &Other ) const noexcept;
        constexpr auto operator<=>( const TVec &Other ) const noexcept;

        [[nodiscard]] constexpr TVec operator+( const TVec &Other ) const noexcept;
        [[nodiscard]] constexpr TVec operator-( const TVec &Other ) const noexcept;
        [[nodiscard]] constexpr TVec operator*( const TVec &Other ) const noexcept;
        [[nodiscard]] constexpr TVec operator/( const TVec &Other ) const noexcept;

        [[nodiscard]] constexpr TVec operator+( Type Scalar ) const noexcept;
        [[nodiscard]] constexpr TVec operator-( Type Scalar ) const noexcept;
        [[nodiscard]] constexpr TVec operator*( Type Scalar ) const noexcept;
        [[nodiscard]] constexpr TVec operator/( Type Scalar ) const noexcept;

        constexpr TVec &operator+=( const TVec &Other ) noexcept;
        constexpr TVec &operator-=( const TVec &Other ) noexcept;
        constexpr TVec &operator*=( const TVec &Other ) noexcept;
        constexpr TVec &operator/=( const TVec &Other ) noexcept;

        [[nodiscard]] constexpr TVec operator-() const noexcept;

        /** @brief Component access by index. Unchecked in release (asserted in debug), like std::span::operator[]. */
        constexpr Type &operator[]( USize Index ) noexcept;
        constexpr const Type &operator[]( USize Index ) const noexcept;

        /** Methods */

        [[nodiscard]] constexpr Type Dot ( const TVec &Other ) const noexcept;
        [[nodiscard]] constexpr TVec Cross ( const TVec &Other ) const noexcept
            requires( Dimension == 3 );

        /** @brief Sum of squared components in Type. Integral instantiations overflow (undefined) when that sum exceeds Type; use
         * Length() for a widened computation. */
        [[nodiscard]] constexpr Type LengthSquared () const noexcept;

        /** @brief Euclidean length, computed on max-component-scaled values so tiny/huge components neither underflow to 0 nor
         * overflow to inf (floating point). */
        [[nodiscard]] constexpr Type Length () const noexcept;

        /** @brief Unit-length copy. Zero and non-finite vectors are returned unchanged (floating point). */
        [[nodiscard]] constexpr TVec Normalize () const noexcept;

        /** @brief Normalized copy of this vector, or Fallback when it has zero length or a non-finite component. */
        [[nodiscard]] constexpr TVec NormalizeOr ( const TVec &Fallback ) const noexcept;

        /** @brief Whether every component of this vector is finite (neither NaN nor infinite). */
        [[nodiscard]] constexpr Bool IsFinite () const noexcept;
    };

    /** Symmetric scalar-on-the-left arithmetic, mirroring the member operators. */
    template <typename Type, USize Dimension>
    [[nodiscard]] constexpr TVec<Type, Dimension> operator+( Type Scalar, const TVec<Type, Dimension> &InVector ) noexcept;

    template <typename Type, USize Dimension>
    [[nodiscard]] constexpr TVec<Type, Dimension> operator-( Type Scalar, const TVec<Type, Dimension> &InVector ) noexcept;

    template <typename Type, USize Dimension>
    [[nodiscard]] constexpr TVec<Type, Dimension> operator*( Type Scalar, const TVec<Type, Dimension> &InVector ) noexcept;

    template <typename Type, USize Dimension>
    [[nodiscard]] constexpr TVec<Type, Dimension> operator/( Type Scalar, const TVec<Type, Dimension> &InVector ) noexcept;

    using FVec2f = TVec<Float32, 2>;
    using FVec3f = TVec<Float32, 3>;
    using FVec4f = TVec<Float32, 4>;

    using FVec2d = TVec<Float64, 2>;
    using FVec3d = TVec<Float64, 3>;
    using FVec4d = TVec<Float64, 4>;

    using FVec2i = TVec<Int32, 2>;
    using FVec3i = TVec<Int32, 3>;
    using FVec4i = TVec<Int32, 4>;

    using FVec2u = TVec<UInt32, 2>;
    using FVec3u = TVec<UInt32, 3>;
    using FVec4u = TVec<UInt32, 4>;

    /**
     * @brief Normalize a plane represented as a vec4 (Normal.xyz, Distance)
     * @param InPlane The input plane to normalize
     * @return A new plane with the normal vector normalized and distance adjusted accordingly
     */
    template <typename Type> [[nodiscard]] constexpr TVec<Type, 4> NormalizePlane ( const TVec<Type, 4> &InPlane ) noexcept;

} // namespace Maths

} // namespace Lumen

#include "Inline/Vec.inl"
