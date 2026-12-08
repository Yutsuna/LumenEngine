/**
 * @file Matrix.inl
 * @brief Inline implementation of the TMatrix struct.
 */

#pragma once

#include <Concepts/TriviallyCopyable.hpp>
#include <Maths/Macros.hpp>
#include <Maths/Matrix.hpp>
#include <Maths/SIMD/SIMD.hpp>

namespace Lumen
{

namespace Maths
{

    /**
     * Ctors
     */

    template <typename Type, USize Rows, USize Columns>
        requires Concepts::CMatrixDimension<Rows, Columns>
    constexpr TMatrix<Type, Rows, Columns>::TMatrix( const Type &Scalar ) noexcept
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

    template <typename Type, USize Rows, USize Columns>
        requires Concepts::CMatrixDimension<Rows, Columns>
    constexpr TMatrix<Type, Rows, Columns>::TMatrix( const ColumnType ( &InColumns )[Columns] ) noexcept
    {
        for ( USize ColIndex = 0; ColIndex < Columns; ++ColIndex )
        {
            Data[ColIndex] = InColumns[ColIndex];
        }
    }

    /**
     * Operators
     */

    template <typename Type, USize Rows, USize Columns>
        requires Concepts::CMatrixDimension<Rows, Columns>
    constexpr TVec<Type, Rows> &TMatrix<Type, Rows, Columns>::operator[]( USize ColumnIndex ) noexcept
    {
        [[assume( ColumnIndex < Columns )]];
        return Data[ColumnIndex];
    }

    /* */

    template <typename Type, USize Rows, USize Columns>
        requires Concepts::CMatrixDimension<Rows, Columns>
    constexpr const TVec<Type, Rows> &TMatrix<Type, Rows, Columns>::operator[]( USize ColumnIndex ) const noexcept
    {
        [[assume( ColumnIndex < Columns )]];
        return Data[ColumnIndex];
    }

    /* */

    template <typename Type, USize Rows, USize Columns>
        requires Concepts::CMatrixDimension<Rows, Columns>
    constexpr TMatrix<Type, Rows, Columns>::RowType TMatrix<Type, Rows, Columns>::GetRow ( USize RowIndex ) const noexcept
    {
        [[assume( RowIndex < Rows )]];
        RowType Result;
        for ( USize ColIndex = 0; ColIndex < Columns; ++ColIndex )
        {
            Result.Data[ColIndex] = Data[ColIndex].Data[RowIndex];
        }
        return Result;
    }

    /* */

    template <typename Type, USize Rows, USize Columns>
        requires Concepts::CMatrixDimension<Rows, Columns>
    constexpr Bool TMatrix<Type, Rows, Columns>::operator==( const TMatrix<Type, Rows, Columns> &Other ) const noexcept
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

    template <typename Type, USize Rows, USize Columns>
        requires Concepts::CMatrixDimension<Rows, Columns>
    constexpr Bool TMatrix<Type, Rows, Columns>::operator!=( const TMatrix<Type, Rows, Columns> &Other ) const noexcept
    {
        return not( *this == Other );
    }

    /* */

    template <typename Type, USize Rows, USize Columns>
        requires Concepts::CMatrixDimension<Rows, Columns>
    constexpr TMatrix<Type, Rows, Columns> TMatrix<Type, Rows, Columns>::Identity () noexcept
        requires Concepts::CSquareMatrix<Rows, Columns>
    {
        return TMatrix( static_cast<Type>( 1 ) );
    }

    /* */

    template <typename Type, USize Rows, USize Columns>
        requires Concepts::CMatrixDimension<Rows, Columns>
    constexpr TMatrix<Type, 4, 4> TMatrix<Type, Rows, Columns>::Translate ( const TVec<Type, 3> &InTranslation ) noexcept
        requires( Rows == 4 and Columns == 4 )
    {
        TMatrix<Type, 4, 4> Result = TMatrix<Type, 4, 4>::Identity();

        Result[3].Data[0] = InTranslation.X;
        Result[3].Data[1] = InTranslation.Y;
        Result[3].Data[2] = InTranslation.Z;

        return Result;
    }

    /* */

    template <typename Type, USize Rows, USize Columns>
        requires Concepts::CMatrixDimension<Rows, Columns>
    constexpr TMatrix<Type, 4, 4> TMatrix<Type, Rows, Columns>::Scale ( const TVec<Type, 3> &InScale ) noexcept
        requires( Rows == 4 and Columns == 4 )
    {
        TMatrix<Type, 4, 4> Result( static_cast<Type>( 0 ) );

        Result[0].Data[0] = InScale.X;
        Result[1].Data[1] = InScale.Y;
        Result[2].Data[2] = InScale.Z;
        Result[3].Data[3] = static_cast<Type>( 1 );

        return Result;
    }

    /* */

    template <typename Type, USize Rows, USize Columns>
        requires Concepts::CMatrixDimension<Rows, Columns>
    constexpr TMatrix<Type, 4, 4> TMatrix<Type, Rows, Columns>::RotateX ( Type InAngleRadians ) noexcept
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

    template <typename Type, USize Rows, USize Columns>
        requires Concepts::CMatrixDimension<Rows, Columns>
    constexpr TMatrix<Type, 4, 4> TMatrix<Type, Rows, Columns>::RotateY ( Type InAngleRadians ) noexcept
        requires( Rows == 4 and Columns == 4 )
    {
        const Type CosAngle = Cos( InAngleRadians );
        const Type SinAngle = Sin( InAngleRadians );

        TMatrix<Type, 4, 4> Result = TMatrix<Type, 4, 4>::Identity();

        Result[0].Data[0] = CosAngle;
        Result[0].Data[2] = SinAngle;
        Result[2].Data[0] = -SinAngle;
        Result[2].Data[2] = CosAngle;

        return Result;
    }

    /* */

    template <typename Type, USize Rows, USize Columns>
        requires Concepts::CMatrixDimension<Rows, Columns>
    constexpr TMatrix<Type, 4, 4> TMatrix<Type, Rows, Columns>::RotateZ ( Type InAngleRadians ) noexcept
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

    template <typename Type, USize Rows, USize Columns>
        requires Concepts::CMatrixDimension<Rows, Columns>
    constexpr TMatrix<Type, 4, 4> TMatrix<Type, Rows, Columns>::Perspective ( Type InFieldOfViewRadians,
                                                                              Type InAspectRatio,
                                                                              Type InNearPlane,
                                                                              Type InFarPlane ) noexcept
        requires( Rows == 4 and Columns == 4 )
    {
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

    template <typename Type, USize Rows, USize Columns>
        requires Concepts::CMatrixDimension<Rows, Columns>
    constexpr TMatrix<Type, 4, 4>
    TMatrix<Type, Rows, Columns>::Orthographic ( Type InWidth, Type InHeight, Type InNearPlane, Type InFarPlane ) noexcept
        requires( Rows == 4 and Columns == 4 )
    {
        TMatrix<Type, 4, 4> Result( static_cast<Type>( 0 ) );

        Result[0].Data[0] = static_cast<Type>( 2 ) / InWidth;
        Result[1].Data[1] = static_cast<Type>( 2 ) / InHeight;
        Result[2].Data[2] = static_cast<Type>( -2 ) / ( InFarPlane - InNearPlane );
        Result[3].Data[3] = static_cast<Type>( 1 );

        Result[3].Data[2] = -( InFarPlane + InNearPlane ) / ( InFarPlane - InNearPlane );

        return Result;
    }

    /* */

    template <typename Type, USize Rows, USize Columns>
        requires Concepts::CMatrixDimension<Rows, Columns>
    constexpr TMatrix<Type, 4, 4> TMatrix<Type, Rows, Columns>::LookAt ( const TVec<Type, 3> &InEye,
                                                                         const TVec<Type, 3> &InTarget,
                                                                         const TVec<Type, 3> &InUp ) noexcept
        requires( Rows == 4 and Columns == 4 )
    {
        const TVec<Type, 3> F = ( InTarget - InEye ).Normalize();
        const TVec<Type, 3> R = F.Cross( InUp ).Normalize();
        const TVec<Type, 3> U = R.Cross( F );

        TMatrix<Type, 4, 4> Result = TMatrix<Type, 4, 4>::Identity();

        Result[0].Data[0] = R.X;
        Result[1].Data[0] = R.Y;
        Result[2].Data[0] = R.Z;

        Result[0].Data[1] = U.X;
        Result[1].Data[1] = U.Y;
        Result[2].Data[1] = U.Z;

        Result[0].Data[2] = -F.X;
        Result[1].Data[2] = -F.Y;
        Result[2].Data[2] = -F.Z;

        Result[3].Data[0] = -R.Dot( InEye );
        Result[3].Data[1] = -U.Dot( InEye );
        Result[3].Data[2] = F.Dot( InEye );

        return Result;
    }

    /* */

    template <typename Type, USize Rows, USize Inner, USize Columns>
    constexpr TMatrix<Type, Rows, Columns> operator*( const TMatrix<Type, Rows, Inner> &Left,
                                                      const TMatrix<Type, Inner, Columns> &Right ) noexcept
    {
        TMatrix<Type, Rows, Columns> Result;

        if constexpr ( ::Lumen::Concepts::CSameAs<Type, Float32> and Rows == 4 and Inner == 4 and Columns == 4 )
        {
            SIMD::MatrixMul4x4( reinterpret_cast<const Float32 *>( &Left ), reinterpret_cast<const Float32 *>( &Right ),
                                reinterpret_cast<Float32 *>( &Result ) );
        }
        else
        {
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
        }

        return Result;
    }

    /* */

    template <typename Type, USize Rows, USize Inner, USize Columns>
    constexpr TMatrix<Type, Rows, Columns> operator*( const TMatrix<Type, Rows, Inner> &Left,
                                                      const TMatrix<Type, Inner, Columns> &&Right ) noexcept
    {
        return Left * Right;
    }

    /* */

    template <typename Type, USize Rows, USize Inner, USize Columns>
    constexpr TMatrix<Type, Rows, Columns> operator*( const TMatrix<Type, Rows, Inner> &&Left,
                                                      const TMatrix<Type, Inner, Columns> &Right ) noexcept
    {
        return Left * Right;
    }

    /* */

    template <typename Type, USize Rows, USize Inner, USize Columns>
    constexpr TMatrix<Type, Rows, Columns> operator*( const TMatrix<Type, Rows, Inner> &&Left,
                                                      const TMatrix<Type, Inner, Columns> &&Right ) noexcept
    {
        return Left * Right;
    }

    /* */

    template <typename Type, USize Rows, USize Columns>
    constexpr TMatrix<Type, Rows, Columns> operator*( const TMatrix<Type, Rows, Columns> &Left, const Type Scalar ) noexcept
    {
        TMatrix<Type, Rows, Columns> Result;

        if constexpr ( ::Lumen::Concepts::CSameAs<Type, Float32> and Rows == 4 and Columns == 4 )
        {
            SIMD::MatrixScalarMul4x4( reinterpret_cast<const Float32 *>( &Left ), static_cast<Float32>( Scalar ),
                                      reinterpret_cast<Float32 *>( &Result ) );
        }
        else
        {
            for ( USize ColIndex = 0; ColIndex < Columns; ++ColIndex )
            {
                for ( USize RowIndex = 0; RowIndex < Rows; ++RowIndex )
                {
                    Result[ColIndex].Data[RowIndex] = Left[ColIndex].Data[RowIndex] * Scalar;
                }
            }
        }

        return Result;
    }

    /* */

    template <typename Type, USize Rows, USize Columns>
    constexpr TMatrix<Type, Rows, Columns> operator+( const TMatrix<Type, Rows, Columns> &Left,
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

    template <typename Type, USize Rows, USize Columns>
    constexpr TMatrix<Type, Rows, Columns> operator+( const TMatrix<Type, Rows, Columns> &Left, const Type Scalar ) noexcept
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

    /**
     * Helper
     */

    template <typename Type, USize Rows, USize Columns>
        requires Concepts::CMatrixDimension<Rows, Columns>
    constexpr TSpan<const Byte> AsBytes ( const TMatrix<Type, Rows, Columns> &InMatrix ) noexcept
    {
        static_assert( Lumen::Concepts::CTriviallyCopyable<TMatrix<Type, Rows, Columns>>,
                       "AsBytes requires a trivially copyable matrix." );
        static_assert( sizeof( TMatrix<Type, Rows, Columns> ) == Rows * Columns * sizeof( Type ),
                       "AsBytes requires padding-free contiguous column storage." );

        return TSpan<const Byte>( reinterpret_cast<const Byte *>( &InMatrix ), sizeof( InMatrix ) );
    }

    /* */

    template <typename Type, USize TRow, USize TColumn>
    Bool
    IsEqual ( const TMatrix<Type, TRow, TColumn> &MatA, const TMatrix<Type, TRow, TColumn> &MatB, const Type InEpsilon ) noexcept
    {
        for ( USize Col = 0; Col < TColumn; ++Col )
        {
            for ( USize Row = 0; Row < TRow; ++Row )
            {
                if constexpr ( Lumen::Concepts::CIsFloatingPoint<Type> )
                {
                    if ( not IsEqual( MatA[Col].Data[Row], MatB[Col].Data[Row], InEpsilon ) )
                    {
                        return false;
                    }
                }
                else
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

} // namespace Maths

} // namespace Lumen
