/**
 * @file Matrix.inl
 * @brief Inline implementation of the TMatrix struct.
 */

#pragma once

#include <Concepts/TriviallyCopyable.hpp>
#include <Maths/Matrix.hpp>
#include <Maths/SIMD/SIMD.hpp>
#include <Maths/Scalar.hpp>

/**
 * Ctors
 */

template <typename Type, Lumen::USize Rows, Lumen::USize Columns>
    requires Lumen::Maths::Concepts::CMatrixDimension<Rows, Columns>
constexpr Lumen::Maths::TMatrix<Type, Rows, Columns>::TMatrix( const Type &Scalar ) noexcept
{
    for ( USize ColIndex = 0; ColIndex < Columns; ++ColIndex )
    {
        for ( USize RowIndex = 0; RowIndex < Rows; ++RowIndex )
        {
            if ( ColIndex == RowIndex )
            {
                Data[ColIndex].Data[RowIndex] = Scalar;
            }
            else
            {
                Data[ColIndex].Data[RowIndex] = static_cast<Type>( 0 );
            }
        }
    }
}

/* */

template <typename Type, Lumen::USize Rows, Lumen::USize Columns>
    requires Lumen::Maths::Concepts::CMatrixDimension<Rows, Columns>
constexpr Lumen::Maths::TMatrix<Type, Rows, Columns>::TMatrix( const ColumnType ( &InColumns )[Columns] ) noexcept
{
    for ( USize ColIndex = 0; ColIndex < Columns; ++ColIndex )
    {
        Data[ColIndex] = InColumns[ColIndex];
    }
}

/* */

template <typename Type, Lumen::USize Rows, Lumen::USize Columns>
    requires Lumen::Maths::Concepts::CMatrixDimension<Rows, Columns>
template <typename... TColumns>
    requires( sizeof...( TColumns ) == Columns and
              ( Lumen::Concepts::CConvertibleTo<TColumns, typename Lumen::Maths::TMatrix<Type, Rows, Columns>::ColumnType> and
                ... ) )
constexpr Lumen::Maths::TMatrix<Type, Rows, Columns>::TMatrix( TColumns &&...InColumns ) noexcept
{
    USize ColIndex = 0;
    ( ( Data[ColIndex++] = ColumnType( static_cast<TColumns &&>( InColumns ) ) ), ... );
}

/**
 * Operators
 */

template <typename Type, Lumen::USize Rows, Lumen::USize Columns>
    requires Lumen::Maths::Concepts::CMatrixDimension<Rows, Columns>
constexpr Lumen::Maths::TVec<Type, Rows> &Lumen::Maths::TMatrix<Type, Rows, Columns>::operator[]( USize ColumnIndex ) noexcept
{
    LUMEN_ASSERT( ColumnIndex < Columns );
    [[assume( ColumnIndex < Columns )]];
    return Data[ColumnIndex];
}

/* */

template <typename Type, Lumen::USize Rows, Lumen::USize Columns>
    requires Lumen::Maths::Concepts::CMatrixDimension<Rows, Columns>
constexpr const Lumen::Maths::TVec<Type, Rows> &
Lumen::Maths::TMatrix<Type, Rows, Columns>::operator[]( USize ColumnIndex ) const noexcept
{
    LUMEN_ASSERT( ColumnIndex < Columns );
    [[assume( ColumnIndex < Columns )]];
    return Data[ColumnIndex];
}

/* */

template <typename Type, Lumen::USize Rows, Lumen::USize Columns>
    requires Lumen::Maths::Concepts::CMatrixDimension<Rows, Columns>
constexpr Type &Lumen::Maths::TMatrix<Type, Rows, Columns>::operator()( USize RowIndex, USize ColumnIndex ) noexcept
{
    LUMEN_ASSERT( RowIndex < Rows and ColumnIndex < Columns );
    [[assume( RowIndex < Rows and ColumnIndex < Columns )]];
    return Data[ColumnIndex].Data[RowIndex];
}

/* */

template <typename Type, Lumen::USize Rows, Lumen::USize Columns>
    requires Lumen::Maths::Concepts::CMatrixDimension<Rows, Columns>
constexpr const Type &Lumen::Maths::TMatrix<Type, Rows, Columns>::operator()( USize RowIndex, USize ColumnIndex ) const noexcept
{
    LUMEN_ASSERT( RowIndex < Rows and ColumnIndex < Columns );
    [[assume( RowIndex < Rows and ColumnIndex < Columns )]];
    return Data[ColumnIndex].Data[RowIndex];
}

/* */

template <typename Type, Lumen::USize Rows, Lumen::USize Columns>
    requires Lumen::Maths::Concepts::CMatrixDimension<Rows, Columns>
constexpr Lumen::Maths::TMatrix<Type, Rows, Columns>::RowType
Lumen::Maths::TMatrix<Type, Rows, Columns>::GetRow ( USize RowIndex ) const noexcept
{
    LUMEN_ASSERT( RowIndex < Rows );
    [[assume( RowIndex < Rows )]];
    RowType Result;
    for ( USize ColIndex = 0; ColIndex < Columns; ++ColIndex )
    {
        Result.Data[ColIndex] = Data[ColIndex].Data[RowIndex];
    }
    return Result;
}

/* */

template <typename Type, Lumen::USize Rows, Lumen::USize Columns>
    requires Lumen::Maths::Concepts::CMatrixDimension<Rows, Columns>
constexpr Lumen::Bool
Lumen::Maths::TMatrix<Type, Rows, Columns>::operator==( const TMatrix<Type, Rows, Columns> &Other ) const noexcept
{
    for ( USize ColIndex = 0; ColIndex < Columns; ++ColIndex )
    {
        if ( Data[ColIndex] != Other.Data[ColIndex] )
        {
            return false;
        }
    }
    return true;
}

/* */

template <typename Type, Lumen::USize Rows, Lumen::USize Columns>
    requires Lumen::Maths::Concepts::CMatrixDimension<Rows, Columns>
constexpr Lumen::Bool
Lumen::Maths::TMatrix<Type, Rows, Columns>::operator!=( const TMatrix<Type, Rows, Columns> &Other ) const noexcept
{
    return not( *this == Other );
}

/* */

template <typename Type, Lumen::USize Rows, Lumen::USize Columns>
    requires Lumen::Maths::Concepts::CMatrixDimension<Rows, Columns>
constexpr Lumen::Maths::TMatrix<Type, Rows, Columns> &
Lumen::Maths::TMatrix<Type, Rows, Columns>::operator+=( const TMatrix<Type, Rows, Columns> &Other ) noexcept
{
    for ( USize ColIndex = 0; ColIndex < Columns; ++ColIndex )
    {
        Data[ColIndex] += Other.Data[ColIndex];
    }
    return *this;
}

/* */

template <typename Type, Lumen::USize Rows, Lumen::USize Columns>
    requires Lumen::Maths::Concepts::CMatrixDimension<Rows, Columns>
constexpr Lumen::Maths::TMatrix<Type, Rows, Columns> &
Lumen::Maths::TMatrix<Type, Rows, Columns>::operator-=( const TMatrix<Type, Rows, Columns> &Other ) noexcept
{
    for ( USize ColIndex = 0; ColIndex < Columns; ++ColIndex )
    {
        Data[ColIndex] -= Other.Data[ColIndex];
    }
    return *this;
}

/* */

template <typename Type, Lumen::USize Rows, Lumen::USize Columns>
    requires Lumen::Maths::Concepts::CMatrixDimension<Rows, Columns>
constexpr Lumen::Maths::TMatrix<Type, Rows, Columns> &
Lumen::Maths::TMatrix<Type, Rows, Columns>::operator*=( const Type Scalar ) noexcept
{
    *this = *this * Scalar;
    return *this;
}

/* */

template <typename Type, Lumen::USize Rows, Lumen::USize Columns>
    requires Lumen::Maths::Concepts::CMatrixDimension<Rows, Columns>
constexpr Lumen::Maths::TMatrix<Type, Rows, Columns> &
Lumen::Maths::TMatrix<Type, Rows, Columns>::operator/=( const Type Scalar ) noexcept
{
    *this = *this / Scalar;
    return *this;
}

/* */

template <typename Type, Lumen::USize Rows, Lumen::USize Columns>
    requires Lumen::Maths::Concepts::CMatrixDimension<Rows, Columns>
constexpr Lumen::Maths::TMatrix<Type, Rows, Columns> Lumen::Maths::TMatrix<Type, Rows, Columns>::Identity () noexcept
    requires Lumen::Maths::Concepts::CSquareMatrix<Rows, Columns>
{
    return TMatrix( static_cast<Type>( 1 ) );
}

/* */

template <typename Type, Lumen::USize Rows, Lumen::USize Columns>
    requires Lumen::Maths::Concepts::CMatrixDimension<Rows, Columns>
constexpr Lumen::Maths::TMatrix<Type, 4, 4>
Lumen::Maths::TMatrix<Type, Rows, Columns>::Translate ( const TVec<Type, 3> &InTranslation ) noexcept
    requires( Rows == 4 and Columns == 4 )
{
    TMatrix<Type, 4, 4> Result = TMatrix<Type, 4, 4>::Identity();

    Result[3].Data[0] = InTranslation.Data[0];
    Result[3].Data[1] = InTranslation.Data[1];
    Result[3].Data[2] = InTranslation.Data[2];

    return Result;
}

/* */

template <typename Type, Lumen::USize Rows, Lumen::USize Columns>
    requires Lumen::Maths::Concepts::CMatrixDimension<Rows, Columns>
constexpr Lumen::Maths::TMatrix<Type, 4, 4>
Lumen::Maths::TMatrix<Type, Rows, Columns>::Scale ( const TVec<Type, 3> &InScale ) noexcept
    requires( Rows == 4 and Columns == 4 )
{
    TMatrix<Type, 4, 4> Result( static_cast<Type>( 0 ) );

    Result[0].Data[0] = InScale.Data[0];
    Result[1].Data[1] = InScale.Data[1];
    Result[2].Data[2] = InScale.Data[2];
    Result[3].Data[3] = static_cast<Type>( 1 );

    return Result;
}

/* */

template <typename Type, Lumen::USize Rows, Lumen::USize Columns>
    requires Lumen::Maths::Concepts::CMatrixDimension<Rows, Columns>
constexpr Lumen::Maths::TMatrix<Type, 4, 4> Lumen::Maths::TMatrix<Type, Rows, Columns>::RotateX ( Type InAngleRadians ) noexcept
    requires( Rows == 4 and Columns == 4 )
{
    const Type CosAngle = Cos( InAngleRadians );
    const Type SinAngle = Sin( InAngleRadians );

    TMatrix<Type, 4, 4> Result = TMatrix<Type, 4, 4>::Identity();

    Result[1].Data[1] = CosAngle;
    Result[1].Data[2] = SinAngle;
    Result[2].Data[1] = -SinAngle;
    Result[2].Data[2] = CosAngle;

    return Result;
}

/* */

template <typename Type, Lumen::USize Rows, Lumen::USize Columns>
    requires Lumen::Maths::Concepts::CMatrixDimension<Rows, Columns>
constexpr Lumen::Maths::TMatrix<Type, 4, 4> Lumen::Maths::TMatrix<Type, Rows, Columns>::RotateY ( Type InAngleRadians ) noexcept
    requires( Rows == 4 and Columns == 4 )
{
    const Type CosAngle = Cos( InAngleRadians );
    const Type SinAngle = Sin( InAngleRadians );

    TMatrix<Type, 4, 4> Result = TMatrix<Type, 4, 4>::Identity();

    /** Right-handed rotation about Y: X axis rotates toward -Z, Z axis toward +X (column-major slots below). */
    Result[0].Data[0] = CosAngle;
    Result[0].Data[2] = -SinAngle;
    Result[2].Data[0] = SinAngle;
    Result[2].Data[2] = CosAngle;

    return Result;
}

/* */

template <typename Type, Lumen::USize Rows, Lumen::USize Columns>
    requires Lumen::Maths::Concepts::CMatrixDimension<Rows, Columns>
constexpr Lumen::Maths::TMatrix<Type, 4, 4> Lumen::Maths::TMatrix<Type, Rows, Columns>::RotateZ ( Type InAngleRadians ) noexcept
    requires( Rows == 4 and Columns == 4 )
{
    const Type CosAngle = Cos( InAngleRadians );
    const Type SinAngle = Sin( InAngleRadians );

    TMatrix<Type, 4, 4> Result = TMatrix<Type, 4, 4>::Identity();

    Result[0].Data[0] = CosAngle;
    Result[0].Data[1] = SinAngle;
    Result[1].Data[0] = -SinAngle;
    Result[1].Data[1] = CosAngle;

    return Result;
}

/* */

template <typename Type, Lumen::USize Rows, Lumen::USize Columns>
    requires Lumen::Maths::Concepts::CMatrixDimension<Rows, Columns>
constexpr Lumen::Maths::TMatrix<Type, 4, 4> Lumen::Maths::TMatrix<Type, Rows, Columns>::Perspective ( Type InFieldOfViewRadians,
                                                                                                      Type InAspectRatio,
                                                                                                      Type InNearPlane,
                                                                                                      Type InFarPlane ) noexcept
    requires( Rows == 4 and Columns == 4 )
{
    LUMEN_ASSERT( InFieldOfViewRadians > static_cast<Type>( 0 ) and InFieldOfViewRadians < Pi<Type> );
    LUMEN_ASSERT( InAspectRatio > static_cast<Type>( 0 ) );
    LUMEN_ASSERT( InNearPlane > static_cast<Type>( 0 ) and InFarPlane > InNearPlane );

    const Type TanHalfFov = Tan( InFieldOfViewRadians / static_cast<Type>( 2 ) );

    TMatrix<Type, 4, 4> Result( static_cast<Type>( 0 ) );

    Result[0].Data[0] = static_cast<Type>( 1 ) / ( InAspectRatio * TanHalfFov );
    Result[1].Data[1] = static_cast<Type>( 1 ) / TanHalfFov;
    Result[2].Data[2] = -( InFarPlane + InNearPlane ) / ( InFarPlane - InNearPlane );
    Result[2].Data[3] = static_cast<Type>( -1 );
    Result[3].Data[2] = -( static_cast<Type>( 2 ) * InFarPlane * InNearPlane ) / ( InFarPlane - InNearPlane );

    return Result;
}

/* */

template <typename Type, Lumen::USize Rows, Lumen::USize Columns>
    requires Lumen::Maths::Concepts::CMatrixDimension<Rows, Columns>
constexpr Lumen::Maths::TMatrix<Type, 4, 4> Lumen::Maths::TMatrix<Type, Rows, Columns>::Orthographic ( Type InWidth,
                                                                                                       Type InHeight,
                                                                                                       Type InNearPlane,
                                                                                                       Type InFarPlane ) noexcept
    requires( Rows == 4 and Columns == 4 )
{
    LUMEN_ASSERT( InWidth != static_cast<Type>( 0 ) and InHeight != static_cast<Type>( 0 ) );
    LUMEN_ASSERT( InNearPlane != InFarPlane );

    TMatrix<Type, 4, 4> Result( static_cast<Type>( 0 ) );

    Result[0].Data[0] = static_cast<Type>( 2 ) / InWidth;
    Result[1].Data[1] = static_cast<Type>( 2 ) / InHeight;
    Result[2].Data[2] = static_cast<Type>( -2 ) / ( InFarPlane - InNearPlane );
    Result[3].Data[3] = static_cast<Type>( 1 );

    Result[3].Data[2] = -( InFarPlane + InNearPlane ) / ( InFarPlane - InNearPlane );

    return Result;
}

/* */

template <typename Type, Lumen::USize Rows, Lumen::USize Columns>
    requires Lumen::Maths::Concepts::CMatrixDimension<Rows, Columns>
constexpr Lumen::Maths::TMatrix<Type, 4, 4> Lumen::Maths::TMatrix<Type, Rows, Columns>::LookAt (
    const TVec<Type, 3> &InEye, const TVec<Type, 3> &InTarget, const TVec<Type, 3> &InUp ) noexcept
    requires( Rows == 4 and Columns == 4 )
{
    LUMEN_ASSERT( InEye != InTarget );
    LUMEN_ASSERT( ( InTarget - InEye ).Cross( InUp ).LengthSquared() != static_cast<Type>( 0 ) );

    const TVec<Type, 3> F = ( InTarget - InEye ).Normalize();
    const TVec<Type, 3> R = F.Cross( InUp ).Normalize();
    const TVec<Type, 3> U = R.Cross( F );

    TMatrix<Type, 4, 4> Result = TMatrix<Type, 4, 4>::Identity();

    Result[0].Data[0] = R.Data[0];
    Result[1].Data[0] = R.Data[1];
    Result[2].Data[0] = R.Data[2];

    Result[0].Data[1] = U.Data[0];
    Result[1].Data[1] = U.Data[1];
    Result[2].Data[1] = U.Data[2];

    Result[0].Data[2] = -F.Data[0];
    Result[1].Data[2] = -F.Data[1];
    Result[2].Data[2] = -F.Data[2];

    Result[3].Data[0] = -R.Dot( InEye );
    Result[3].Data[1] = -U.Dot( InEye );
    Result[3].Data[2] = F.Dot( InEye );

    return Result;
}

/* */

template <typename Type, Lumen::USize Rows, Lumen::USize Inner, Lumen::USize Columns>
constexpr Lumen::Maths::TMatrix<Type, Rows, Columns>
Lumen::Maths::operator*( const TMatrix<Type, Rows, Inner> &Left, const TMatrix<Type, Inner, Columns> &Right ) noexcept
{
    TMatrix<Type, Rows, Columns> Result;

    /**
     * Native-SIMD fast path (runtime only): MatrixMul4x4 is declared by the SSE/NEON backends only, so the
     * call is preprocessed away on the generic backend where the scalar loop below is used instead. The
     * backend adds products in inner-index order, matching the scalar loop's accumulation order.
     */
    if constexpr ( ::Lumen::Concepts::CSameAs<Type, Float32> and Rows == 4 and Inner == 4 and Columns == 4 )
    {
        static_assert( sizeof( TMatrix<Float32, 4, 4> ) == 64 and alignof( TMatrix<Float32, 4, 4> ) == 16,
                       "The SIMD 4x4 fast path requires the packed, 16-byte aligned FMat4x4f storage." );
        if !consteval
        {
#if defined( LUMEN_SIMD_SSE ) || defined( LUMEN_SIMD_NEON )
            SIMD::MatrixMul4x4( reinterpret_cast<const Float32 *>( &Left ), reinterpret_cast<const Float32 *>( &Right ),
                                reinterpret_cast<Float32 *>( &Result ) );
            return Result;
#endif
        }
    }

    for ( USize ColIndex = 0; ColIndex < Columns; ++ColIndex )
    {
        for ( USize RowIndex = 0; RowIndex < Rows; ++RowIndex )
        {
            Type Sum = static_cast<Type>( 0 );

            for ( USize InnerIndex = 0; InnerIndex < Inner; ++InnerIndex )
            {
                Sum += Left[InnerIndex].Data[RowIndex] * Right[ColIndex].Data[InnerIndex];
            }
            Result[ColIndex].Data[RowIndex] = Sum;
        }
    }

    return Result;
}

/* */

template <typename Type, Lumen::USize Rows, Lumen::USize Columns>
constexpr Lumen::Maths::TMatrix<Type, Rows, Columns> Lumen::Maths::operator*( const TMatrix<Type, Rows, Columns> &Left,
                                                                              const Type Scalar ) noexcept
{
    TMatrix<Type, Rows, Columns> Result;

    if constexpr ( ::Lumen::Concepts::CSameAs<Type, Float32> and Rows == 4 and Columns == 4 )
    {
        static_assert( sizeof( TMatrix<Float32, 4, 4> ) == 64 and alignof( TMatrix<Float32, 4, 4> ) == 16,
                       "The SIMD 4x4 fast path requires the packed, 16-byte aligned FMat4x4f storage." );
        if !consteval
        {
#if defined( LUMEN_SIMD_SSE ) || defined( LUMEN_SIMD_NEON )
            SIMD::MatrixScalarMul4x4( reinterpret_cast<const Float32 *>( &Left ), static_cast<Float32>( Scalar ),
                                      reinterpret_cast<Float32 *>( &Result ) );
            return Result;
#endif
        }
    }

    for ( USize ColIndex = 0; ColIndex < Columns; ++ColIndex )
    {
        for ( USize RowIndex = 0; RowIndex < Rows; ++RowIndex )
        {
            Result[ColIndex].Data[RowIndex] = Left[ColIndex].Data[RowIndex] * Scalar;
        }
    }

    return Result;
}

/* */

template <typename Type, Lumen::USize Rows, Lumen::USize Columns>
constexpr Lumen::Maths::TMatrix<Type, Rows, Columns> Lumen::Maths::operator*( const Type Scalar,
                                                                              const TMatrix<Type, Rows, Columns> &Right ) noexcept
{
    return Right * Scalar;
}

/* */

template <typename Type, Lumen::USize Rows, Lumen::USize Columns>
constexpr Lumen::Maths::TMatrix<Type, Rows, Columns> Lumen::Maths::operator/( const TMatrix<Type, Rows, Columns> &Left,
                                                                              const Type Scalar ) noexcept
{
    TMatrix<Type, Rows, Columns> Result;

    if constexpr ( Lumen::Concepts::CIsIntegral<Type> )
    {
        LUMEN_ASSERT( Scalar != static_cast<Type>( 0 ) );
        [[assume( Scalar != static_cast<Type>( 0 ) )]];
    }
    /** Direct division on every path: reciprocal multiplication overflows for subnormal scalars. */
    for ( USize ColIndex = 0; ColIndex < Columns; ++ColIndex )
    {
        for ( USize RowIndex = 0; RowIndex < Rows; ++RowIndex )
        {
            Result[ColIndex].Data[RowIndex] = Left[ColIndex].Data[RowIndex] / Scalar;
        }
    }

    return Result;
}

/* */

template <typename Type, Lumen::USize Rows, Lumen::USize Columns>
constexpr Lumen::Maths::TMatrix<Type, Rows, Columns> Lumen::Maths::operator+( const TMatrix<Type, Rows, Columns> &Left,
                                                                              const TMatrix<Type, Rows, Columns> &Right ) noexcept
{
    TMatrix<Type, Rows, Columns> Result;

    for ( USize ColIndex = 0; ColIndex < Columns; ++ColIndex )
    {
        for ( USize RowIndex = 0; RowIndex < Rows; ++RowIndex )
        {
            Result[ColIndex].Data[RowIndex] = Left[ColIndex].Data[RowIndex] + Right[ColIndex].Data[RowIndex];
        }
    }

    return Result;
}

/* */

template <typename Type, Lumen::USize Rows, Lumen::USize Columns>
constexpr Lumen::Maths::TMatrix<Type, Rows, Columns> Lumen::Maths::operator+( const TMatrix<Type, Rows, Columns> &Left,
                                                                              const Type Scalar ) noexcept
{
    TMatrix<Type, Rows, Columns> Result;

    for ( USize ColIndex = 0; ColIndex < Columns; ++ColIndex )
    {
        for ( USize RowIndex = 0; RowIndex < Rows; ++RowIndex )
        {
            Result[ColIndex].Data[RowIndex] = Left[ColIndex].Data[RowIndex] + Scalar;
        }
    }

    return Result;
}

/* */

template <typename Type, Lumen::USize Rows, Lumen::USize Columns>
constexpr Lumen::Maths::TMatrix<Type, Rows, Columns> Lumen::Maths::operator-( const TMatrix<Type, Rows, Columns> &Left,
                                                                              const TMatrix<Type, Rows, Columns> &Right ) noexcept
{
    TMatrix<Type, Rows, Columns> Result;

    for ( USize ColIndex = 0; ColIndex < Columns; ++ColIndex )
    {
        for ( USize RowIndex = 0; RowIndex < Rows; ++RowIndex )
        {
            Result[ColIndex].Data[RowIndex] = Left[ColIndex].Data[RowIndex] - Right[ColIndex].Data[RowIndex];
        }
    }

    return Result;
}

/* */

template <typename Type, Lumen::USize Rows, Lumen::USize Columns>
constexpr Lumen::Maths::TMatrix<Type, Rows, Columns> Lumen::Maths::operator-( const TMatrix<Type, Rows, Columns> &Left,
                                                                              const Type Scalar ) noexcept
{
    TMatrix<Type, Rows, Columns> Result;

    for ( USize ColIndex = 0; ColIndex < Columns; ++ColIndex )
    {
        for ( USize RowIndex = 0; RowIndex < Rows; ++RowIndex )
        {
            Result[ColIndex].Data[RowIndex] = Left[ColIndex].Data[RowIndex] - Scalar;
        }
    }

    return Result;
}

/* */

template <typename Type, Lumen::USize Rows, Lumen::USize Columns>
constexpr Lumen::Maths::TMatrix<Type, Rows, Columns>
Lumen::Maths::operator-( const TMatrix<Type, Rows, Columns> &Operand ) noexcept
{
    TMatrix<Type, Rows, Columns> Result;

    for ( USize ColIndex = 0; ColIndex < Columns; ++ColIndex )
    {
        for ( USize RowIndex = 0; RowIndex < Rows; ++RowIndex )
        {
            Result[ColIndex].Data[RowIndex] = -Operand[ColIndex].Data[RowIndex];
        }
    }

    return Result;
}

/* */

template <typename Type, Lumen::USize Rows, Lumen::USize Columns>
constexpr Lumen::Maths::TVec<Type, Rows> Lumen::Maths::operator*( const TMatrix<Type, Rows, Columns> &Left,
                                                                  const TVec<Type, Columns> &InVector ) noexcept
{
    TVec<Type, Rows> Result;

    for ( USize ColumnIndex = 0; ColumnIndex < Columns; ++ColumnIndex )
    {
        Result += Left[ColumnIndex] * InVector.Data[ColumnIndex];
    }

    return Result;
}

/* */

/**
 * Helper
 */

template <typename Type, Lumen::USize Rows, Lumen::USize Columns>
    requires Lumen::Maths::Concepts::CMatrixDimension<Rows, Columns>
constexpr Lumen::TSpan<const Lumen::Byte> Lumen::Maths::AsBytes ( const TMatrix<Type, Rows, Columns> &InMatrix ) noexcept
{
    static_assert( Lumen::Concepts::CTriviallyCopyable<TMatrix<Type, Rows, Columns>>,
                   "AsBytes requires a trivially copyable matrix." );
    static_assert( sizeof( TMatrix<Type, Rows, Columns> ) == Rows * Columns * sizeof( Type ),
                   "AsBytes requires padding-free contiguous column storage." );

    return { reinterpret_cast<const Byte *>( &InMatrix ), sizeof( InMatrix ) };
}

/* */

template <typename Type> constexpr Type Lumen::Maths::Determinant3 ( const TMatrix<Type, 4, 4> &InMatrix ) noexcept
{
    const Type M00 = InMatrix[0].Data[0];
    const Type M01 = InMatrix[1].Data[0];
    const Type M02 = InMatrix[2].Data[0];
    const Type M10 = InMatrix[0].Data[1];
    const Type M11 = InMatrix[1].Data[1];
    const Type M12 = InMatrix[2].Data[1];
    const Type M20 = InMatrix[0].Data[2];
    const Type M21 = InMatrix[1].Data[2];
    const Type M22 = InMatrix[2].Data[2];

    return M00 * ( M11 * M22 - M12 * M21 ) - M01 * ( M10 * M22 - M12 * M20 ) + M02 * ( M10 * M21 - M11 * M20 );
}

/* */

template <typename Type>
constexpr Lumen::Maths::TMatrix<Type, 3, 3> Lumen::Maths::Cofactor3 ( const TMatrix<Type, 4, 4> &InMatrix ) noexcept
{
    const Type M00 = InMatrix[0].Data[0];
    const Type M01 = InMatrix[1].Data[0];
    const Type M02 = InMatrix[2].Data[0];
    const Type M10 = InMatrix[0].Data[1];
    const Type M11 = InMatrix[1].Data[1];
    const Type M12 = InMatrix[2].Data[1];
    const Type M20 = InMatrix[0].Data[2];
    const Type M21 = InMatrix[1].Data[2];
    const Type M22 = InMatrix[2].Data[2];

    const Type C00 = ( M11 * M22 - M12 * M21 );
    const Type C01 = -( M10 * M22 - M12 * M20 );
    const Type C02 = ( M10 * M21 - M11 * M20 );
    const Type C10 = -( M01 * M22 - M02 * M21 );
    const Type C11 = ( M00 * M22 - M02 * M20 );
    const Type C12 = -( M00 * M21 - M01 * M20 );
    const Type C20 = ( M01 * M12 - M02 * M11 );
    const Type C21 = -( M00 * M12 - M02 * M10 );
    const Type C22 = ( M00 * M11 - M01 * M10 );

    return TMatrix<Type, 3, 3>{ TVec<Type, 3>{ C00, C10, C20 }, TVec<Type, 3>{ C01, C11, C21 }, TVec<Type, 3>{ C02, C12, C22 } };
}

/* */

template <typename Type>
constexpr Lumen::Maths::TVec<Type, 3> Lumen::Maths::TransformPoint ( const TMatrix<Type, 4, 4> &InMatrix,
                                                                     const TVec<Type, 3> &InPoint ) noexcept
{
    const TVec<Type, 4> Transformed = InMatrix * TVec<Type, 4>{ InPoint.Data[0], InPoint.Data[1], InPoint.Data[2], Type{ 1 } };
    return TVec<Type, 3>{ Transformed.Data[0], Transformed.Data[1], Transformed.Data[2] };
}

/* */

template <typename Type>
constexpr Lumen::Maths::TVec<Type, 3> Lumen::Maths::TransformDirection ( const TMatrix<Type, 4, 4> &InMatrix,
                                                                         const TVec<Type, 3> &InDirection ) noexcept
{
    const TVec<Type, 4> Transformed =
        InMatrix * TVec<Type, 4>{ InDirection.Data[0], InDirection.Data[1], InDirection.Data[2], Type{ 0 } };
    return TVec<Type, 3>{ Transformed.Data[0], Transformed.Data[1], Transformed.Data[2] };
}

/* */

template <typename Type>
constexpr Lumen::Maths::TVec<Type, 3> Lumen::Maths::TransformNormal ( const TMatrix<Type, 4, 4> &InMatrix,
                                                                      const TVec<Type, 3> &InNormal ) noexcept
{
    const Type Det = Determinant3( InMatrix );
    if ( Det == static_cast<Type>( 0 ) )
    {
        return InNormal;
    }

    return ( Cofactor3( InMatrix ) * InNormal ) / Det;
}

/* */

template <typename Type, Lumen::USize TRow, Lumen::USize TColumn>
constexpr Lumen::Bool Lumen::Maths::IsEqual ( const TMatrix<Type, TRow, TColumn> &MatA,
                                              const TMatrix<Type, TRow, TColumn> &MatB,
                                              const Type InEpsilon ) noexcept
{
    if constexpr ( Lumen::Concepts::CIsFloatingPoint<Type> )
    {
        for ( USize Col = 0; Col < TColumn; ++Col )
        {
            for ( USize Row = 0; Row < TRow; ++Row )
            {
                if ( not IsEqual( MatA[Col].Data[Row], MatB[Col].Data[Row], InEpsilon ) )
                {
                    return false;
                }
            }
        }
    }
    else
    {
        for ( USize Col = 0; Col < TColumn; ++Col )
        {
            for ( USize Row = 0; Row < TRow; ++Row )
            {
                if ( MatA[Col].Data[Row] != MatB[Col].Data[Row] )
                {
                    return false;
                }
            }
        }
    }

    return true;
}
