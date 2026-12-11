/**
 * @file Vec.inl
 * @brief Inline implementation of the TVec operations declared in Vec.hpp.
 */

#pragma once

#include <Maths/Scalar.hpp>
#include <Maths/Vec.hpp>

#include <Concepts/Numeric.hpp>
#include <Concepts/SameAs.hpp>

#include <bit>
#include <cmath>

/**
 * @brief Loads the four lanes of a 4-vector from its register-backed storage.
 * @param InVec The vector whose lanes are loaded.
 * @return The register holding (x, y, z, w).
 */
[[nodiscard]] inline Lumen::Maths::SIMD::FSimdFloat
Lumen::Maths::Internal::LoadRegister ( const Lumen::Maths::TVec<Lumen::Float32, 4> &InVec ) noexcept
{
    /** bit_cast (not a union-member read) keeps the lane transfer well-defined: no inactive-member access. */
    return std::bit_cast<SIMD::FSimdFloat>( InVec.Data );
}

/* */

/**
 * @brief Lifts a packed 3-vector into a register, zeroing the fourth lane.
 * @param InVec The vector whose lanes are loaded.
 * @return The register holding (x, y, z, 0).
 */
[[nodiscard]] inline Lumen::Maths::SIMD::FSimdFloat
Lumen::Maths::Internal::LoadRegister ( const Lumen::Maths::TVec<Lumen::Float32, 3> &InVec ) noexcept
{
    return SIMD::FSimdFloat::FromScalars( InVec.Data[0], InVec.Data[1], InVec.Data[2], 0.0F );
}

/* */

/**
 * @brief Stores a register into the register-backed storage of a 4-vector.
 * @param OutVec The vector receiving the lanes.
 * @param InRegister The register to store.
 */
inline void Lumen::Maths::Internal::StoreRegister ( Lumen::Maths::TVec<Lumen::Float32, 4> &OutVec,
                                                    const Lumen::Maths::SIMD::FSimdFloat &InRegister ) noexcept
{
    Float32 Lanes[4]{};
    InRegister.StoreUnaligned( Lanes );
    for ( USize LaneIndex = 0; LaneIndex < 4; ++LaneIndex )
    {
        OutVec.Data[LaneIndex] = Lanes[LaneIndex];
    }
}

/* */

/**
 * @brief Stores the first three lanes of a register into a packed 3-vector; the fourth lane is discarded.
 * @param OutVec The vector receiving the lanes.
 * @param InRegister The register to store.
 */
inline void Lumen::Maths::Internal::StoreRegister ( Lumen::Maths::TVec<Lumen::Float32, 3> &OutVec,
                                                    const Lumen::Maths::SIMD::FSimdFloat &InRegister ) noexcept
{
    Float32 Lanes[4]{};
    InRegister.StoreUnaligned( Lanes );
    OutVec.Data[0] = Lanes[0];
    OutVec.Data[1] = Lanes[1];
    OutVec.Data[2] = Lanes[2];
}

/* */

/** @brief Largest absolute component; the scale factor for overflow/underflow-safe length computations. */
template <typename Type, Lumen::USize InDimension>
[[nodiscard]] constexpr Type
Lumen::Maths::Internal::MaxAbsComponent ( const Lumen::Maths::TVec<Type, InDimension> &InVec ) noexcept
{
    Type Result = static_cast<Type>( 0 );
    for ( USize Index = 0; Index < InDimension; ++Index )
    {
        Result = Max( Result, Abs( InVec.Data[Index] ) );
    }
    return Result;
}

/* */

template <typename Type, Lumen::USize Dimension>
    requires Lumen::Maths::Concepts::CVecDimension<Type, Dimension>

constexpr Lumen::Maths::TVec<Type, Dimension>::TVec() noexcept : Internal::TVecData<Type, Dimension>{}
{
    /* */
}

/* */

/**
 * @brief Construct a Vec by converting from another Vec of a different type but the same dimension
 *
 * @param Other The Vec to convert from
 * @return A new Vec with component values converted from Other
 */

template <typename Type, Lumen::USize Dimension>
    requires Lumen::Maths::Concepts::CVecDimension<Type, Dimension>

template <typename OtherType>
constexpr Lumen::Maths::TVec<Type, Dimension>::TVec( const TVec<OtherType, Dimension> &Other ) noexcept
{
    for ( USize Index = 0; Index < Dimension; ++Index )
    {
        this->Data[Index] = static_cast<Type>( Other.Data[Index] );
    }
}

/* */

/**
 * Construct a Vec with all components set to the same value
 *
 * @param Value The value to set all components to
 * @return A vector with all components set to Value
 */

template <typename Type, Lumen::USize Dimension>
    requires Lumen::Maths::Concepts::CVecDimension<Type, Dimension>

constexpr Lumen::Maths::TVec<Type, Dimension>::TVec( const Type &Value ) noexcept
{
    for ( USize Index = 0; Index < Dimension; ++Index )
    {
        this->Data[Index] = Value;
    }
}

/* */

/**
 * Construct a Vec with the given component values
 *
 * @param Args The values to set each component to
 * @return A vector with components set to the given values
 */

template <typename Type, Lumen::USize Dimension>
    requires Lumen::Maths::Concepts::CVecDimension<Type, Dimension>

template <typename... TArgs>
    requires( sizeof...( TArgs ) == Dimension and ( Lumen::Concepts::CConvertibleTo<TArgs, Type> && ... ) )

constexpr Lumen::Maths::TVec<Type, Dimension>::TVec( TArgs &&...Args ) noexcept
    : Internal::TVecData<Type, Dimension>{ static_cast<Type>( Args )... }
{
    /** Empty */
}

/* */

template <typename Type, Lumen::USize Dimension>
    requires Lumen::Maths::Concepts::CVecDimension<Type, Dimension>

constexpr Lumen::Bool Lumen::Maths::TVec<Type, Dimension>::operator==( const TVec<Type, Dimension> &Other ) const noexcept
{
    for ( USize Index = 0; Index < Dimension; ++Index )
    {
        if ( this->Data[Index] != Other.Data[Index] )
        {
            return false;
        }
    }
    return true;
}

/* */

template <typename Type, Lumen::USize Dimension>
    requires Lumen::Maths::Concepts::CVecDimension<Type, Dimension>

constexpr Lumen::Bool Lumen::Maths::TVec<Type, Dimension>::operator!=( const TVec<Type, Dimension> &Other ) const noexcept
{
    return not( *this == Other );
}

/* */

template <typename Type, Lumen::USize Dimension>
    requires Lumen::Maths::Concepts::CVecDimension<Type, Dimension>

constexpr auto Lumen::Maths::TVec<Type, Dimension>::operator<=>( const TVec<Type, Dimension> &Other ) const noexcept
{
    for ( USize Index = 0; Index < Dimension; ++Index )
    {
        if ( const auto Comp = this->Data[Index] <=> Other.Data[Index]; Comp != 0 )
        {
            return Comp;
        }
    }
    return this->Data[0] <=> Other.Data[0];
}

/**
 * Arithmetic operators. At runtime, TVec<Float32, 3> and TVec<Float32, 4> compute through a
 * SIMD register (see Internal::LoadRegister); in constant evaluation they take the portable
 * scalar path below, where every operation stays exact. Division is lane-wise direct division
 * (IEEE) on both paths: reciprocal multiplication overflows to inf for subnormal scalars.
 */

template <typename Type, Lumen::USize Dimension>
    requires Lumen::Maths::Concepts::CVecDimension<Type, Dimension>

constexpr Lumen::Maths::TVec<Type, Dimension> Lumen::Maths::TVec<Type, Dimension>::operator+( const TVec &Other ) const noexcept
{
    if constexpr ( Internal::HasSimdRegister<Type, Dimension> )
    {
        if !consteval
        {
            TVec Result;
            Internal::StoreRegister( Result, Internal::LoadRegister( *this ).Add( Internal::LoadRegister( Other ) ) );
            return Result;
        }
    }

    TVec Result;
    for ( USize Index = 0; Index < Dimension; ++Index )
    {
        Result.Data[Index] = this->Data[Index] + Other.Data[Index];
    }
    return Result;
}

/* */

template <typename Type, Lumen::USize Dimension>
    requires Lumen::Maths::Concepts::CVecDimension<Type, Dimension>

constexpr Lumen::Maths::TVec<Type, Dimension> Lumen::Maths::TVec<Type, Dimension>::operator-( const TVec &Other ) const noexcept
{
    if constexpr ( Internal::HasSimdRegister<Type, Dimension> )
    {
        if !consteval
        {
            TVec Result;
            Internal::StoreRegister( Result, Internal::LoadRegister( *this ).Sub( Internal::LoadRegister( Other ) ) );
            return Result;
        }
    }

    TVec Result;
    for ( USize Index = 0; Index < Dimension; ++Index )
    {
        Result.Data[Index] = this->Data[Index] - Other.Data[Index];
    }
    return Result;
}

/* */

template <typename Type, Lumen::USize Dimension>
    requires Lumen::Maths::Concepts::CVecDimension<Type, Dimension>

constexpr Lumen::Maths::TVec<Type, Dimension> Lumen::Maths::TVec<Type, Dimension>::operator*( const TVec &Other ) const noexcept
{
    if constexpr ( Internal::HasSimdRegister<Type, Dimension> )
    {
        if !consteval
        {
            TVec Result;
            Internal::StoreRegister( Result, Internal::LoadRegister( *this ).Mul( Internal::LoadRegister( Other ) ) );
            return Result;
        }
    }

    TVec Result;
    for ( USize Index = 0; Index < Dimension; ++Index )
    {
        Result.Data[Index] = this->Data[Index] * Other.Data[Index];
    }
    return Result;
}

/* */

template <typename Type, Lumen::USize Dimension>
    requires Lumen::Maths::Concepts::CVecDimension<Type, Dimension>

constexpr Lumen::Maths::TVec<Type, Dimension> Lumen::Maths::TVec<Type, Dimension>::operator/( const TVec &Other ) const noexcept
{
    if constexpr ( Internal::HasSimdRegister<Type, Dimension> )
    {
        if !consteval
        {
            TVec Result;
            Internal::StoreRegister( Result, Internal::LoadRegister( *this ).Div( Internal::LoadRegister( Other ) ) );
            return Result;
        }
    }

    TVec Result;
    for ( USize Index = 0; Index < Dimension; ++Index )
    {
        Result.Data[Index] = this->Data[Index] / Other.Data[Index];
    }
    return Result;
}

/* */

template <typename Type, Lumen::USize Dimension>
    requires Lumen::Maths::Concepts::CVecDimension<Type, Dimension>

constexpr Lumen::Maths::TVec<Type, Dimension> Lumen::Maths::TVec<Type, Dimension>::operator+( Type Scalar ) const noexcept
{
    if constexpr ( Internal::HasSimdRegister<Type, Dimension> )
    {
        if !consteval
        {
            TVec Result;
            Internal::StoreRegister( Result, Internal::LoadRegister( *this ).Add( SIMD::FSimdFloat::Broadcast( Scalar ) ) );
            return Result;
        }
    }

    TVec Result;
    for ( USize Index = 0; Index < Dimension; ++Index )
    {
        Result.Data[Index] = this->Data[Index] + Scalar;
    }
    return Result;
}

/* */

template <typename Type, Lumen::USize Dimension>
    requires Lumen::Maths::Concepts::CVecDimension<Type, Dimension>

constexpr Lumen::Maths::TVec<Type, Dimension> Lumen::Maths::TVec<Type, Dimension>::operator-( Type Scalar ) const noexcept
{
    if constexpr ( Internal::HasSimdRegister<Type, Dimension> )
    {
        if !consteval
        {
            TVec Result;
            Internal::StoreRegister( Result, Internal::LoadRegister( *this ).Sub( SIMD::FSimdFloat::Broadcast( Scalar ) ) );
            return Result;
        }
    }

    TVec Result;
    for ( USize Index = 0; Index < Dimension; ++Index )
    {
        Result.Data[Index] = this->Data[Index] - Scalar;
    }
    return Result;
}

/* */

template <typename Type, Lumen::USize Dimension>
    requires Lumen::Maths::Concepts::CVecDimension<Type, Dimension>

constexpr Lumen::Maths::TVec<Type, Dimension> Lumen::Maths::TVec<Type, Dimension>::operator*( Type Scalar ) const noexcept
{
    if constexpr ( Internal::HasSimdRegister<Type, Dimension> )
    {
        if !consteval
        {
            TVec Result;
            Internal::StoreRegister( Result, Internal::LoadRegister( *this ).Mul( SIMD::FSimdFloat::Broadcast( Scalar ) ) );
            return Result;
        }
    }

    TVec Result;
    for ( USize Index = 0; Index < Dimension; ++Index )
    {
        Result.Data[Index] = this->Data[Index] * Scalar;
    }
    return Result;
}

/* */

template <typename Type, Lumen::USize Dimension>
    requires Lumen::Maths::Concepts::CVecDimension<Type, Dimension>

constexpr Lumen::Maths::TVec<Type, Dimension> Lumen::Maths::TVec<Type, Dimension>::operator/( Type Scalar ) const noexcept
{
    /**
     * Only the integral path assumes a non-zero divisor (integer division by zero is undefined anyway).
     * Floating-point division by zero stays defined IEEE behavior (inf/NaN lanes), so no assume there.
     */
    if constexpr ( Lumen::Concepts::CIsIntegral<Type> )
    {
        LUMEN_ASSERT( Scalar != static_cast<Type>( 0 ) );
        [[assume( Scalar != static_cast<Type>( 0 ) )]];
    }

    if constexpr ( Internal::HasSimdRegister<Type, Dimension> )
    {
        if !consteval
        {
            TVec Result;
            Internal::StoreRegister( Result, Internal::LoadRegister( *this ).Div( SIMD::FSimdFloat::Broadcast( Scalar ) ) );
            return Result;
        }
    }

    TVec Result;
    for ( USize Index = 0; Index < Dimension; ++Index )
    {
        Result.Data[Index] = this->Data[Index] / Scalar;
    }

    return Result;
}

/* */

template <typename Type, Lumen::USize Dimension>
    requires Lumen::Maths::Concepts::CVecDimension<Type, Dimension>

constexpr Lumen::Maths::TVec<Type, Dimension> &Lumen::Maths::TVec<Type, Dimension>::operator+=( const TVec &Other ) noexcept
{
    if constexpr ( Internal::HasSimdRegister<Type, Dimension> )
    {
        if !consteval
        {
            *this = *this + Other;
            return *this;
        }
    }

    for ( USize Index = 0; Index < Dimension; ++Index )
    {
        this->Data[Index] += Other.Data[Index];
    }
    return *this;
}

/* */

template <typename Type, Lumen::USize Dimension>
    requires Lumen::Maths::Concepts::CVecDimension<Type, Dimension>

constexpr Lumen::Maths::TVec<Type, Dimension> &Lumen::Maths::TVec<Type, Dimension>::operator-=( const TVec &Other ) noexcept
{
    if constexpr ( Internal::HasSimdRegister<Type, Dimension> )
    {
        if !consteval
        {
            *this = *this - Other;
            return *this;
        }
    }

    for ( USize Index = 0; Index < Dimension; ++Index )
    {
        this->Data[Index] -= Other.Data[Index];
    }
    return *this;
}

/* */

template <typename Type, Lumen::USize Dimension>
    requires Lumen::Maths::Concepts::CVecDimension<Type, Dimension>

constexpr Lumen::Maths::TVec<Type, Dimension> &Lumen::Maths::TVec<Type, Dimension>::operator*=( const TVec &Other ) noexcept
{
    if constexpr ( Internal::HasSimdRegister<Type, Dimension> )
    {
        if !consteval
        {
            *this = *this * Other;
            return *this;
        }
    }

    for ( USize Index = 0; Index < Dimension; ++Index )
    {
        this->Data[Index] *= Other.Data[Index];
    }
    return *this;
}

/* */

template <typename Type, Lumen::USize Dimension>
    requires Lumen::Maths::Concepts::CVecDimension<Type, Dimension>

constexpr Lumen::Maths::TVec<Type, Dimension> &Lumen::Maths::TVec<Type, Dimension>::operator/=( const TVec &Other ) noexcept
{
    if constexpr ( Internal::HasSimdRegister<Type, Dimension> )
    {
        if !consteval
        {
            *this = *this / Other;
            return *this;
        }
    }

    for ( USize Index = 0; Index < Dimension; ++Index )
    {
        this->Data[Index] /= Other.Data[Index];
    }
    return *this;
}

/* */

template <typename Type, Lumen::USize Dimension>
    requires Lumen::Maths::Concepts::CVecDimension<Type, Dimension>

constexpr Lumen::Maths::TVec<Type, Dimension> Lumen::Maths::TVec<Type, Dimension>::operator-() const noexcept
{
    if constexpr ( Internal::HasSimdRegister<Type, Dimension> )
    {
        if !consteval
        {
            TVec Result;
            Internal::StoreRegister( Result, Internal::LoadRegister( *this ).Negate() );
            return Result;
        }
    }

    TVec Result;
    for ( USize Index = 0; Index < Dimension; ++Index )
    {
        Result.Data[Index] = -this->Data[Index];
    }
    return Result;
}

/* */

template <typename Type, Lumen::USize Dimension>
    requires Lumen::Maths::Concepts::CVecDimension<Type, Dimension>

constexpr Type &Lumen::Maths::TVec<Type, Dimension>::operator[]( USize Index ) noexcept
{
    LUMEN_ASSERT( Index < Dimension );
    [[assume( Index < Dimension )]];
    return this->Data[Index];
}

/* */

template <typename Type, Lumen::USize Dimension>
    requires Lumen::Maths::Concepts::CVecDimension<Type, Dimension>

constexpr const Type &Lumen::Maths::TVec<Type, Dimension>::operator[]( USize Index ) const noexcept
{
    LUMEN_ASSERT( Index < Dimension );
    [[assume( Index < Dimension )]];
    return this->Data[Index];
}

/* */

template <typename Type, Lumen::USize Dimension>
    requires Lumen::Maths::Concepts::CVecDimension<Type, Dimension>

constexpr Lumen::Bool Lumen::Maths::TVec<Type, Dimension>::IsFinite () const noexcept
{
    for ( USize Index = 0; Index < Dimension; ++Index )
    {
        if ( not Lumen::Maths::IsFinite( this->Data[Index] ) )
        {
            return false;
        }
    }
    return true;
}

/* */

template <typename Type, Lumen::USize Dimension>
    requires Lumen::Maths::Concepts::CVecDimension<Type, Dimension>

constexpr Type Lumen::Maths::TVec<Type, Dimension>::Dot ( const TVec &Other ) const noexcept
{
    if constexpr ( Internal::HasSimdRegister<Type, Dimension> )
    {
        if !consteval
        {
            return Internal::LoadRegister( *this ).Mul( Internal::LoadRegister( Other ) ).HorizontalSum();
        }
    }

    Type Result = static_cast<Type>( 0 );
    for ( USize Index = 0; Index < Dimension; ++Index )
    {
        Result += this->Data[Index] * Other.Data[Index];
    }
    return Result;
}

/* */

template <typename Type, Lumen::USize Dimension>
    requires Lumen::Maths::Concepts::CVecDimension<Type, Dimension>

constexpr Lumen::Maths::TVec<Type, Dimension> Lumen::Maths::TVec<Type, Dimension>::Cross ( const TVec &Other ) const noexcept
    requires( Dimension == 3 )
{
    if constexpr ( Internal::HasSimdRegister<Type, Dimension> )
    {
        if !consteval
        {
            const SIMD::FSimdFloat Left       = Internal::LoadRegister( *this );
            const SIMD::FSimdFloat Right      = Internal::LoadRegister( Other );
            const SIMD::FSimdFloat FirstTerm  = Left.ShuffleYZX().Mul( Right.ShuffleZXY() );
            const SIMD::FSimdFloat SecondTerm = Left.ShuffleZXY().Mul( Right.ShuffleYZX() );
            TVec Result;
            Internal::StoreRegister( Result, FirstTerm.Sub( SecondTerm ) );
            return Result;
        }
    }

    return TVec( ( this->Data[1] * Other.Data[2] ) - ( this->Data[2] * Other.Data[1] ),
                 ( this->Data[2] * Other.Data[0] ) - ( this->Data[0] * Other.Data[2] ),
                 ( this->Data[0] * Other.Data[1] ) - ( this->Data[1] * Other.Data[0] ) );
}

/* */

template <typename Type, Lumen::USize Dimension>
    requires Lumen::Maths::Concepts::CVecDimension<Type, Dimension>

constexpr Type Lumen::Maths::TVec<Type, Dimension>::LengthSquared () const noexcept
{
    return this->Dot( *this );
}

/* */

template <typename Type, Lumen::USize Dimension>
    requires Lumen::Maths::Concepts::CVecDimension<Type, Dimension>

constexpr Type Lumen::Maths::TVec<Type, Dimension>::Length () const noexcept
{
    if constexpr ( Lumen::Concepts::CIsFloatingPoint<Type> )
    {
        /**
         * Scaled computation: squaring the raw components in Type underflows to 0 for (1e-25, 0, 0) and
         * overflows to inf for (1e20, 0, 0). Dividing by the largest component first keeps every squared
         * term in [0, Dimension], so the result is correct across the whole finite range.
         */
        if ( not this->IsFinite() )
        {
            return std::numeric_limits<Type>::quiet_NaN();
        }
        const Type Scale = Internal::MaxAbsComponent( *this );
        if ( Scale == static_cast<Type>( 0 ) )
        {
            return static_cast<Type>( 0 );
        }
        Type ScaledSumSq = static_cast<Type>( 0 );
        for ( USize Index = 0; Index < Dimension; ++Index )
        {
            const Type Scaled = this->Data[Index] / Scale;
            ScaledSumSq += Scaled * Scaled;
        }
        return Scale * static_cast<Type>( std::sqrt( static_cast<Float64>( ScaledSumSq ) ) );
    }
    else
    {
        /** Float64 accumulation: squaring in Type overflows signed arithmetic for large components. */
        Float64 SumSq = 0.0;
        for ( USize Index = 0; Index < Dimension; ++Index )
        {
            const Float64 Component = static_cast<Float64>( this->Data[Index] );
            SumSq += Component * Component;
        }
        const Float64 Len     = std::sqrt( SumSq );
        const Float64 MaxType = static_cast<Float64>( std::numeric_limits<Type>::max() );
        /** >=, not >: for Int64/UInt64-max components Len and MaxType-as-Float64 are both exactly 2^63,
            and converting 2^63 back to a signed Type would be undefined. */
        return Len >= MaxType ? std::numeric_limits<Type>::max() : static_cast<Type>( Len );
    }
}

/* */

template <typename Type, Lumen::USize Dimension>
    requires Lumen::Maths::Concepts::CVecDimension<Type, Dimension>

constexpr Lumen::Maths::TVec<Type, Dimension> Lumen::Maths::TVec<Type, Dimension>::Normalize () const noexcept
{
    if constexpr ( Lumen::Concepts::CIsFloatingPoint<Type> )
    {
        const Type Scale = Internal::MaxAbsComponent( *this );
        if ( ( Scale == static_cast<Type>( 0 ) ) or ( not this->IsFinite() ) )
        {
            return *this;
        }
        Type ScaledSumSq  = static_cast<Type>( 0 );
        TVec ScaledResult = *this;
        for ( USize Index = 0; Index < Dimension; ++Index )
        {
            ScaledResult.Data[Index] = this->Data[Index] / Scale;
            ScaledSumSq += ScaledResult.Data[Index] * ScaledResult.Data[Index];
        }
        const Type InvScaledLen = static_cast<Type>( 1 ) / static_cast<Type>( std::sqrt( static_cast<Float64>( ScaledSumSq ) ) );
        return ScaledResult * InvScaledLen;
    }
    else
    {
        const Type Len = this->Length();
        if ( Len > static_cast<Type>( 0 ) )
        {
            return *this / Len;
        }
        return *this;
    }
}

/* */

template <typename Type, Lumen::USize Dimension>
    requires Lumen::Maths::Concepts::CVecDimension<Type, Dimension>

constexpr Lumen::Maths::TVec<Type, Dimension>
Lumen::Maths::TVec<Type, Dimension>::NormalizeOr ( const TVec<Type, Dimension> &Fallback ) const noexcept
{
    if constexpr ( Lumen::Concepts::CIsFloatingPoint<Type> )
    {
        if ( ( Internal::MaxAbsComponent( *this ) == static_cast<Type>( 0 ) ) or ( not this->IsFinite() ) )
        {
            return Fallback;
        }
        return Normalize();
    }
    else
    {
        return Length() > static_cast<Type>( 0 ) ? Normalize() : Fallback;
    }
}

/* */

template <typename Type>
constexpr Lumen::Maths::TVec<Type, 4> Lumen::Maths::NormalizePlane ( const TVec<Type, 4> &InPlane ) noexcept
{
    if constexpr ( Lumen::Concepts::CIsFloatingPoint<Type> )
    {
        /** Same policy as Normalize: zero or non-finite normals leave the plane unchanged. */
        const TVec<Type, 3> Normal{ InPlane.Data[0], InPlane.Data[1], InPlane.Data[2] };
        const Type Mag = Normal.Length();
        if ( ( Mag == static_cast<Type>( 0 ) ) or ( not IsFinite( Mag ) ) )
        {
            return InPlane;
        }
        return InPlane / Mag;
    }
    else
    {
        const TVec<Type, 3> Normal{ InPlane.Data[0], InPlane.Data[1], InPlane.Data[2] };
        const Type Mag = Normal.Length();

        if ( Mag != static_cast<Type>( 0 ) )
        {
            /** Direct division: reciprocal-then-truncate would scale integral planes to all-zero (1/5 == 0). */
            return InPlane / Mag;
        }

        return InPlane;
    }
}

/* */

template <typename Type, Lumen::USize Dimension>
constexpr Lumen::Maths::TVec<Type, Dimension> Lumen::Maths::operator+( Type Scalar,
                                                                       const TVec<Type, Dimension> &InVector ) noexcept
{
    return InVector + Scalar;
}

/* */

template <typename Type, Lumen::USize Dimension>
constexpr Lumen::Maths::TVec<Type, Dimension> Lumen::Maths::operator-( Type Scalar,
                                                                       const TVec<Type, Dimension> &InVector ) noexcept
{
    TVec<Type, Dimension> Result;
    for ( USize Index = 0; Index < Dimension; ++Index )
    {
        Result.Data[Index] = Scalar - InVector.Data[Index];
    }
    return Result;
}

/* */

template <typename Type, Lumen::USize Dimension>
constexpr Lumen::Maths::TVec<Type, Dimension> Lumen::Maths::operator*( Type Scalar,
                                                                       const TVec<Type, Dimension> &InVector ) noexcept
{
    return InVector * Scalar;
}

/* */

template <typename Type, Lumen::USize Dimension>
constexpr Lumen::Maths::TVec<Type, Dimension> Lumen::Maths::operator/( Type Scalar,
                                                                       const TVec<Type, Dimension> &InVector ) noexcept
{
    TVec<Type, Dimension> Result;
    for ( USize Index = 0; Index < Dimension; ++Index )
    {
        Result.Data[Index] = Scalar / InVector.Data[Index];
    }
    return Result;
}
