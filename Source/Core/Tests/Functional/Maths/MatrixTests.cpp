/**
 * @file MatrixTests.cpp
 * @brief Exhaustive functional tests for Maths::TMatrix and TransformAABB.
 */

#include <Maths/Matrix.hpp>
#include <Maths/Ray.hpp>
#include <Maths/Scalar.hpp>
#include <Maths/Vec.hpp>
#include <Tests/UnitTest.hpp>

#include <cstring>

namespace Lumen
{

/**
 * Private
 */

namespace
{

    template <typename Type, USize R, USize C>
    void CheckRowAndColumnAccess ( const Maths::TMatrix<Type, R, C> &M, const Type Tolerance )
    {
        for ( USize Col = 0; Col < C; ++Col )
        {
            for ( USize Row = 0; Row < R; ++Row )
            {
                /** Build a row vector and compare against M.GetRow(Row)[Col]. */
                auto RowVec = M.GetRow( Row );
                LUMEN_CHECK_TRUE( std::fabs( RowVec.Data[Col] - M[Col].Data[Row] ) <= Tolerance );
            }
        }
    }

    /**
     *  Compile-time invariants
     */

    /** Dimensions accepted: any non-zero up to 4. */
    static_assert( Maths::Concepts::CMatrixDimension<1, 1> );
    static_assert( Maths::Concepts::CMatrixDimension<4, 4> );
    static_assert( Maths::Concepts::CMatrixDimension<2, 3> );
    static_assert( not Maths::Concepts::CMatrixDimension<0, 1> );
    static_assert( not Maths::Concepts::CMatrixDimension<1, 0> );
    static_assert( not Maths::Concepts::CMatrixDimension<5, 5> );
    static_assert( not Maths::Concepts::CMatrixDimension<1, 5> );

    static_assert( Maths::Concepts::CSquareMatrix<2, 2> );
    static_assert( not Maths::Concepts::CSquareMatrix<2, 3> );
    static_assert( Maths::Concepts::CSquareMatrix<4, 4> );

    /** Factory methods only exist for square 4×4. */
    static_assert( requires { Maths::FMat4x4f::Identity(); } );
    static_assert( requires { Maths::FMat4x4f::Translate( Maths::FVec3f{} ); } );
    static_assert( requires { Maths::FMat4x4f::Perspective( 1.0F, 1.0F, 0.1F, 1000.0F ); } );
    static_assert( requires { Maths::FMat4x4f::LookAt( Maths::FVec3f{}, Maths::FVec3f{}, Maths::FVec3f{} ); } );

    /** Aliases */
    static_assert( Concepts::CIsSame<Maths::FMat2x2f, Maths::TMatrix<Float32, 2, 2>> );
    static_assert( Concepts::CIsSame<Maths::FMat3x3f, Maths::TMatrix<Float32, 3, 3>> );
    static_assert( Concepts::CIsSame<Maths::FMat4x4f, Maths::TMatrix<Float32, 4, 4>> );
    static_assert( Concepts::CIsSame<Maths::FMat2x2d, Maths::TMatrix<Float64, 2, 2>> );
    static_assert( Concepts::CIsSame<Maths::FMat3x3d, Maths::TMatrix<Float64, 3, 3>> );
    static_assert( Concepts::CIsSame<Maths::FMat4x4d, Maths::TMatrix<Float64, 4, 4>> );

    /**
     *  Construction
     */

    LUMEN_TEST( Matrix_Ctor, DefaultIsUninitialised_DoNotAssertValue )
    {
        /** The default ctor is `= default` and does not zero-init Data[]. */
        /** We only assert that the object is constructible and usable. */
        Maths::FMat4x4f M;

        /** Writable, readable (values unspecified). */
        M[0].Data[0] = 1.0F;
        LUMEN_CHECK_EQ( M[0].Data[0], 1.0F );
    }

    LUMEN_TEST( Matrix_Ctor, ScalarDiagonal )
    {
        const Maths::FMat3x3f M( 2.0F );
        for ( USize Col = 0; Col < 3; ++Col )
        {
            for ( USize Row = 0; Row < 3; ++Row )
            {
                const Float32 Expected = ( Col == Row ) ? 2.0F : 0.0F;
                LUMEN_CHECK_EQ( M[Col].Data[Row], Expected );
            }
        }
    }

    LUMEN_TEST( Matrix_Ctor, ScalarZero )
    {
        const Maths::FMat4x4f M( 0.0F );
        for ( USize Col = 0; Col < 4; ++Col )
        {
            for ( USize Row = 0; Row < 4; ++Row )
            {
                LUMEN_CHECK_EQ( M[Col].Data[Row], 0.0F );
            }
        }
    }

    LUMEN_TEST( Matrix_Ctor, FromColumnArray )
    {
        const Maths::TVec<Float32, 2> Columns[2] = { Maths::TVec<Float32, 2>( 1.0F, 2.0F ),
                                                     Maths::TVec<Float32, 2>( 3.0F, 4.0F ) };
        const Maths::TMatrix<Float32, 2, 2> M( Columns );

        LUMEN_CHECK_EQ( M[0].Data[0], 1.0F );
        LUMEN_CHECK_EQ( M[0].Data[1], 2.0F );
        LUMEN_CHECK_EQ( M[1].Data[0], 3.0F );
        LUMEN_CHECK_EQ( M[1].Data[1], 4.0F );
    }

    LUMEN_TEST( Matrix_Ctor, CopyAndMove )
    {
        Maths::FMat2x2f A( 3.0F );
        Maths::FMat2x2f B( A );
        LUMEN_CHECK_TRUE( A == B );

        Maths::FMat2x2f C;
        C = A;
        LUMEN_CHECK_TRUE( A == C );

        Maths::FMat2x2f D;
        D = std::move( B );
        LUMEN_CHECK_TRUE( A == D );
    }

    /**
     *  Column access (operator[])
     */

    LUMEN_TEST( Matrix_Column, MutableAccess )
    {
        Maths::FMat3x3f M( 0.0F );

        M[1].Data[2] = 42.0F;
        LUMEN_CHECK_EQ( M[1].Data[2], 42.0F );

        M[2].X = 1.0F;
        LUMEN_CHECK_EQ( M[2].Data[0], 1.0F );
    }

    LUMEN_TEST( Matrix_Column, ConstAccess )
    {
        Maths::FMat3x3f M( 7.0F );
        const auto &CM = M;
        LUMEN_CHECK_EQ( CM[0].Data[0], 7.0F );
        LUMEN_CHECK_EQ( CM[1].Data[1], 7.0F );
        LUMEN_CHECK_EQ( CM[2].Data[2], 7.0F );
    }

    /**
     *  GetRow
     */

    LUMEN_TEST( Matrix_GetRow, RowOfIdentity )
    {
        const Maths::FMat3x3f M( 1.0F );
        const Maths::FVec3f R0 = M.GetRow( 0 );
        const Maths::FVec3f R1 = M.GetRow( 1 );
        const Maths::FVec3f R2 = M.GetRow( 2 );

        LUMEN_CHECK_TRUE( R0 == Maths::FVec3f( 1.0F, 0.0F, 0.0F ) );
        LUMEN_CHECK_TRUE( R1 == Maths::FVec3f( 0.0F, 1.0F, 0.0F ) );
        LUMEN_CHECK_TRUE( R2 == Maths::FVec3f( 0.0F, 0.0F, 1.0F ) );
    }

    LUMEN_TEST( Matrix_GetRow, RowOfCustomMatrix )
    {
        /** Column-major fill. */
        const Maths::TVec<Float32, 2> C0[2] = { Maths::TVec<Float32, 2>( 1.0F, 2.0F ), Maths::TVec<Float32, 2>( 3.0F, 4.0F ) };
        const Maths::TMatrix<Float32, 2, 2> M( C0 );

        const auto R0 = M.GetRow( 0 );
        const auto R1 = M.GetRow( 1 );

        /** row 0 = { M[0].X, M[1].X } = { 1, 3 } */
        LUMEN_CHECK_EQ( R0.Data[0], 1.0F );
        LUMEN_CHECK_EQ( R0.Data[1], 3.0F );

        /** row 1 = { M[0].Y, M[1].Y } = { 2, 4 } */
        LUMEN_CHECK_EQ( R1.Data[0], 2.0F );
        LUMEN_CHECK_EQ( R1.Data[1], 4.0F );
    }

    LUMEN_TEST( Matrix_GetRow, RowOfNonSquareMatrix )
    {
        Maths::FMat3x4d M( 0.0 );
        M[0].Data[0] = 1.0;
        M[0].Data[1] = 2.0;
        M[0].Data[2] = 3.0;
        M[1].Data[0] = 4.0;
        M[1].Data[1] = 5.0;
        M[1].Data[2] = 6.0;
        M[2].Data[0] = 7.0;
        M[2].Data[1] = 8.0;
        M[2].Data[2] = 9.0;

        /** Row 1 of a 3×4 matrix is a 4-vector. */
        const auto Row = M.GetRow( 1 );
        LUMEN_CHECK_EQ( Row.Data[0], 2.0 );
        LUMEN_CHECK_EQ( Row.Data[1], 5.0 );
        LUMEN_CHECK_EQ( Row.Data[2], 8.0 );
    }

    /**
     *  Equality
     */

    LUMEN_TEST( Matrix_Compare, IdentityEqualsIdentity )
    {
        LUMEN_CHECK_TRUE( Maths::FMat4x4f::Identity() == Maths::FMat4x4f::Identity() );
    }

    LUMEN_TEST( Matrix_Compare, DifferentNotEqual )
    {
        LUMEN_CHECK_TRUE( Maths::FMat4x4f::Identity() != Maths::FMat4x4f( 0.0F ) );
    }

    LUMEN_TEST( Matrix_Compare, OneElementDiffers )
    {
        Maths::FMat3x3f A( 1.0F );
        Maths::FMat3x3f B( 1.0F );
        B[0].Data[1] = 0.001F;

        LUMEN_CHECK_TRUE( A != B );
    }

    /**
     *  Factories: Identity
     */

    LUMEN_TEST( Matrix_Identity, DiagonalIsOne )
    {
        const auto I = Maths::FMat4x4f::Identity();
        for ( USize Col = 0; Col < 4; ++Col )
        {
            for ( USize Row = 0; Row < 4; ++Row )
            {
                const Float32 Expected = ( Col == Row ) ? 1.0F : 0.0F;
                LUMEN_CHECK_EQ( I[Col].Data[Row], Expected );
            }
        }
    }

    LUMEN_TEST( Matrix_Identity, IdentityTimesMatrixIsMatrix )
    {
        const auto I = Maths::FMat4x4f::Identity();
        const auto M = Maths::FMat4x4f::Translate( Maths::FVec3f( 1.0F, 2.0F, 3.0F ) );

        LUMEN_CHECK_TRUE( Maths::IsEqual( I * M, M ) );
        LUMEN_CHECK_TRUE( Maths::IsEqual( M * I, M ) );
    }

    /**
     *  Factories: Translate / Scale
     */

    LUMEN_TEST( Matrix_Translate, LastColumnHoldsTranslation )
    {
        const auto M = Maths::FMat4x4f::Translate( Maths::FVec3f( 10.0F, 20.0F, 30.0F ) );

        LUMEN_CHECK_EQ( M[3].Data[0], 10.0F );
        LUMEN_CHECK_EQ( M[3].Data[1], 20.0F );
        LUMEN_CHECK_EQ( M[3].Data[2], 30.0F );
        LUMEN_CHECK_EQ( M[3].Data[3], 1.0F );
    }

    LUMEN_TEST( Matrix_Translate, LinearPartIsIdentity )
    {
        const auto M = Maths::FMat4x4f::Translate( Maths::FVec3f( 5.0F, 6.0F, 7.0F ) );

        LUMEN_CHECK_EQ( M[0].Data[0], 1.0F );
        LUMEN_CHECK_EQ( M[1].Data[1], 1.0F );
        LUMEN_CHECK_EQ( M[2].Data[2], 1.0F );

        LUMEN_CHECK_EQ( M[0].Data[1], 0.0F );
        LUMEN_CHECK_EQ( M[1].Data[0], 0.0F );
        LUMEN_CHECK_EQ( M[2].Data[0], 0.0F );
    }

    LUMEN_TEST( Matrix_Translate, ZeroIsIdentity )
    {
        const auto M = Maths::FMat4x4f::Translate( Maths::FVec3f( 0.0F ) );
        LUMEN_CHECK_TRUE( M == Maths::FMat4x4f::Identity() );
    }

    LUMEN_TEST( Matrix_Scale, DiagonalHasScale )
    {
        const auto M = Maths::FMat4x4f::Scale( Maths::FVec3f( 2.0F, 3.0F, 4.0F ) );

        LUMEN_CHECK_EQ( M[0].Data[0], 2.0F );
        LUMEN_CHECK_EQ( M[1].Data[1], 3.0F );
        LUMEN_CHECK_EQ( M[2].Data[2], 4.0F );
        LUMEN_CHECK_EQ( M[3].Data[3], 1.0F );
    }

    LUMEN_TEST( Matrix_Scale, OffDiagonalsAreZero )
    {
        const auto M = Maths::FMat4x4f::Scale( Maths::FVec3f( 2.0F, 3.0F, 4.0F ) );
        for ( USize Col = 0; Col < 4; ++Col )
        {
            for ( USize Row = 0; Row < 4; ++Row )
            {
                if ( Col != Row )
                {
                    LUMEN_CHECK_EQ( M[Col].Data[Row], 0.0F );
                }
            }
        }
    }

    /**
     *  Factories: Rotations
     */

    LUMEN_TEST( Matrix_RotateX, ZeroIsIdentity )
    {
        const auto M = Maths::FMat4x4f::RotateX( 0.0F );
        LUMEN_CHECK_TRUE( Maths::IsEqual( M, Maths::FMat4x4f::Identity() ) );
    }

    LUMEN_TEST( Matrix_RotateX, QuarterTurnRotatesYToZ )
    {
        const Float32 HalfPi = Maths::HalfPi<Float32>;
        const auto M         = Maths::FMat4x4f::RotateX( HalfPi );

        const Maths::FVec3f YAxis( 0.0F, 1.0F, 0.0F );
        /** Column-major matrix * column vector = sum over columns scaled by v[col]. */
        const Maths::FVec3f YRotated( M[0].X * YAxis.X + M[1].X * YAxis.Y + M[2].X * YAxis.Z + M[3].X,
                                      M[0].Y * YAxis.X + M[1].Y * YAxis.Y + M[2].Y * YAxis.Z + M[3].Y,
                                      M[0].Z * YAxis.X + M[1].Z * YAxis.Y + M[2].Z * YAxis.Z + M[3].Z );

        LUMEN_CHECK_TRUE( std::fabs( YRotated.X ) < 1.0E-4F );
        LUMEN_CHECK_TRUE( std::fabs( YRotated.Y ) < 1.0E-4F );
        LUMEN_CHECK_TRUE( std::fabs( YRotated.Z - 1.0F ) < 1.0E-4F );
    }

    LUMEN_TEST( Matrix_RotateY, QuarterTurnRotatesZToX )
    {
        const Float32 HalfPi = Maths::HalfPi<Float32>;
        const auto M         = Maths::FMat4x4f::RotateY( HalfPi );

        /** Right-handed about +Y: Z axis -> +X axis, X axis -> -Z axis (RH Ry = [cos, 0, sin; 0, 1, 0; -sin, 0, cos]). */
        LUMEN_CHECK_TRUE( std::fabs( M[0].Data[0] ) < 1.0E-4F );
        LUMEN_CHECK_TRUE( std::fabs( M[0].Data[2] + 1.0F ) < 1.0E-4F );
        LUMEN_CHECK_TRUE( std::fabs( M[2].Data[0] - 1.0F ) < 1.0E-4F );
        LUMEN_CHECK_TRUE( std::fabs( M[2].Data[2] ) < 1.0E-4F );

        const Maths::FVec3f ZRotated = Maths::TransformDirection( M, Maths::FVec3f( 0.0F, 0.0F, 1.0F ) );
        LUMEN_CHECK_TRUE( std::fabs( ZRotated.X - 1.0F ) < 1.0E-4F );
        LUMEN_CHECK_TRUE( std::fabs( ZRotated.Y ) < 1.0E-4F );
        LUMEN_CHECK_TRUE( std::fabs( ZRotated.Z ) < 1.0E-4F );

        const Maths::FVec3f XRotated = Maths::TransformDirection( M, Maths::FVec3f( 1.0F, 0.0F, 0.0F ) );
        LUMEN_CHECK_TRUE( std::fabs( XRotated.X ) < 1.0E-4F );
        LUMEN_CHECK_TRUE( std::fabs( XRotated.Y ) < 1.0E-4F );
        LUMEN_CHECK_TRUE( std::fabs( XRotated.Z + 1.0F ) < 1.0E-4F );
    }

    LUMEN_TEST( Matrix_Rotations, QuarterTurnsAreRightHanded )
    {
        /** Golden RH directions for every axis (catches a sign flip on any single axis). */
        const Float32 HalfPi = Maths::HalfPi<Float32>;

        const Maths::FVec3f XByZ =
            Maths::TransformDirection( Maths::FMat4x4f::RotateZ( HalfPi ), Maths::FVec3f( 1.0F, 0.0F, 0.0F ) );
        LUMEN_CHECK_TRUE( std::fabs( XByZ.X ) < 1.0E-4F );
        LUMEN_CHECK_TRUE( std::fabs( XByZ.Y - 1.0F ) < 1.0E-4F );
        LUMEN_CHECK_TRUE( std::fabs( XByZ.Z ) < 1.0E-4F );

        const Maths::FVec3f YByX =
            Maths::TransformDirection( Maths::FMat4x4f::RotateX( HalfPi ), Maths::FVec3f( 0.0F, 1.0F, 0.0F ) );
        LUMEN_CHECK_TRUE( std::fabs( YByX.X ) < 1.0E-4F );
        LUMEN_CHECK_TRUE( std::fabs( YByX.Y ) < 1.0E-4F );
        LUMEN_CHECK_TRUE( std::fabs( YByX.Z - 1.0F ) < 1.0E-4F );

        const Maths::FVec3f XByY =
            Maths::TransformDirection( Maths::FMat4x4f::RotateY( HalfPi ), Maths::FVec3f( 1.0F, 0.0F, 0.0F ) );
        LUMEN_CHECK_TRUE( std::fabs( XByY.X ) < 1.0E-4F );
        LUMEN_CHECK_TRUE( std::fabs( XByY.Y ) < 1.0E-4F );
        LUMEN_CHECK_TRUE( std::fabs( XByY.Z + 1.0F ) < 1.0E-4F );
    }

    LUMEN_TEST( Matrix_RotateZ, QuarterTurnRotatesXToY )
    {
        const Float32 HalfPi = Maths::HalfPi<Float32>;
        const auto M         = Maths::FMat4x4f::RotateZ( HalfPi );

        LUMEN_CHECK_TRUE( std::fabs( M[0].Data[0] ) < 1.0E-4F );
        LUMEN_CHECK_TRUE( std::fabs( M[0].Data[1] - 1.0F ) < 1.0E-4F );
        LUMEN_CHECK_TRUE( std::fabs( M[1].Data[0] + 1.0F ) < 1.0E-4F );
        LUMEN_CHECK_TRUE( std::fabs( M[1].Data[1] ) < 1.0E-4F );
    }

    LUMEN_TEST( Matrix_Rotations, HalfTurnIsNegationOfIdentityOnPlane )
    {
        /** Rotate by pi about Z: cos = -1, sin = 0 */
        const Float32 Pi = Maths::Pi<Float32>;
        const auto M     = Maths::FMat4x4f::RotateZ( Pi );

        LUMEN_CHECK_TRUE( std::fabs( M[0].Data[0] + 1.0F ) < 1.0E-4F );
        LUMEN_CHECK_TRUE( std::fabs( M[1].Data[1] + 1.0F ) < 1.0E-4F );
        LUMEN_CHECK_TRUE( std::fabs( M[0].Data[1] ) < 1.0E-4F );
        LUMEN_CHECK_TRUE( std::fabs( M[1].Data[0] ) < 1.0E-4F );
    }

    /**
     *  Factories: Perspective
     */

    LUMEN_TEST( Matrix_Perspective, EntryLayout )
    {
        const Float32 Fov    = Maths::HalfPi<Float32>;
        const Float32 Aspect = 16.0F / 9.0F;
        const Float32 NearZ  = 0.1F;
        const Float32 FarZ   = 1000.0F;

        const auto M = Maths::FMat4x4f::Perspective( Fov, Aspect, NearZ, FarZ );

        const Float32 TanHalf = Maths::Tan( Fov * 0.5F );

        LUMEN_CHECK_TRUE( std::fabs( M[0].Data[0] - 1.0F / ( Aspect * TanHalf ) ) < 1.0E-4F );
        LUMEN_CHECK_TRUE( std::fabs( M[1].Data[1] - ( 1.0F / TanHalf ) ) < 1.0E-4F );
        LUMEN_CHECK_TRUE( std::fabs( M[2].Data[2] - ( -( FarZ + NearZ ) / ( FarZ - NearZ ) ) ) < 1.0E-4F );
        LUMEN_CHECK_TRUE( std::fabs( M[2].Data[3] + 1.0F ) < 1.0E-4F );
        LUMEN_CHECK_TRUE( std::fabs( M[3].Data[2] - ( -( 2.0F * FarZ * NearZ ) / ( FarZ - NearZ ) ) ) < 1.0E-4F );

        /** Untouched entries */
        LUMEN_CHECK_EQ( M[0].Data[1], 0.0F );
        LUMEN_CHECK_EQ( M[1].Data[0], 0.0F );
        LUMEN_CHECK_EQ( M[3].Data[3], 0.0F );
    }

    /**
     *  Factories: Orthographic
     */

    LUMEN_TEST( Matrix_Orthographic, EntryLayout )
    {
        const auto M = Maths::FMat4x4f::Orthographic( 2.0F, 2.0F, 0.1F, 100.0F );

        LUMEN_CHECK_TRUE( std::fabs( M[0].Data[0] - 1.0F ) < 1.0E-4F ); /** 2/2 */
        LUMEN_CHECK_TRUE( std::fabs( M[1].Data[1] - 1.0F ) < 1.0E-4F ); /** 2/2 */
        LUMEN_CHECK_TRUE( std::fabs( M[2].Data[2] + ( 2.0F / 99.9F ) ) < 1.0E-4F );
        LUMEN_CHECK_TRUE( std::fabs( M[3].Data[2] + ( 100.1F / 99.9F ) ) < 1.0E-4F );
        LUMEN_CHECK_EQ( M[3].Data[3], 1.0F );
    }

    /**
     *  Factories: LookAt
     */

    LUMEN_TEST( Matrix_LookAt, FromOriginTowardsNegativeZ )
    {
        const Maths::FVec3f Eye( 0.0F, 0.0F, 0.0F );
        const Maths::FVec3f Target( 0.0F, 0.0F, -1.0F );
        const Maths::FVec3f Up( 0.0F, 1.0F, 0.0F );

        const auto M = Maths::FMat4x4f::LookAt( Eye, Target, Up );

        LUMEN_CHECK_TRUE( std::fabs( M[0].Data[0] - 1.0F ) < 1.0E-4F ); /** R.X */
        LUMEN_CHECK_TRUE( std::fabs( M[1].Data[0] ) < 1.0E-4F );        /** R.Y */
        LUMEN_CHECK_TRUE( std::fabs( M[2].Data[0] ) < 1.0E-4F );        /** R.Z */

        LUMEN_CHECK_TRUE( std::fabs( M[0].Data[1] ) < 1.0E-4F );        /** U.X */
        LUMEN_CHECK_TRUE( std::fabs( M[1].Data[1] - 1.0F ) < 1.0E-4F ); /** U.Y */
        LUMEN_CHECK_TRUE( std::fabs( M[2].Data[1] ) < 1.0E-4F );        /** U.Z */

        LUMEN_CHECK_TRUE( std::fabs( M[0].Data[2] ) < 1.0E-4F );        /** F.X */
        LUMEN_CHECK_TRUE( std::fabs( M[1].Data[2] ) < 1.0E-4F );        /** F.Y */
        LUMEN_CHECK_TRUE( std::fabs( M[2].Data[2] - 1.0F ) < 1.0E-4F ); /** -F.Z */

        /** Translation part is zero (eye at origin). */
        LUMEN_CHECK_TRUE( std::fabs( M[3].Data[0] ) < 1.0E-4F );
        LUMEN_CHECK_TRUE( std::fabs( M[3].Data[1] ) < 1.0E-4F );
        LUMEN_CHECK_TRUE( std::fabs( M[3].Data[2] ) < 1.0E-4F );
    }

    LUMEN_TEST( Matrix_LookAt, EyeAtOriginLookingNegativeZIsRigidTransform )
    {
        const auto M = Maths::FMat4x4f::LookAt( Maths::FVec3f( 0.0F, 0.0F, 0.0F ), Maths::FVec3f( 0.0F, 0.0F, -1.0F ),
                                                Maths::FVec3f( 0.0F, 1.0F, 0.0F ) );

        /** Upper 3×3 must be orthonormal: length of each column is 1 and mutually orthogonal. */
        const Maths::FVec3f C0( M[0].Data[0], M[0].Data[1], M[0].Data[2] );
        const Maths::FVec3f C1( M[1].Data[0], M[1].Data[1], M[1].Data[2] );
        const Maths::FVec3f C2( M[2].Data[0], M[2].Data[1], M[2].Data[2] );

        LUMEN_CHECK_TRUE( std::fabs( C0.Length() - 1.0F ) < 1.0E-4F );
        LUMEN_CHECK_TRUE( std::fabs( C1.Length() - 1.0F ) < 1.0E-4F );
        LUMEN_CHECK_TRUE( std::fabs( C2.Length() - 1.0F ) < 1.0E-4F );

        LUMEN_CHECK_TRUE( std::fabs( C0.Dot( C1 ) ) < 1.0E-4F );
        LUMEN_CHECK_TRUE( std::fabs( C0.Dot( C2 ) ) < 1.0E-4F );
        LUMEN_CHECK_TRUE( std::fabs( C1.Dot( C2 ) ) < 1.0E-4F );
    }

    LUMEN_TEST( Matrix_LookAt, NonOriginEyeBakesTranslation )
    {
        const Maths::FVec3f Eye( 5.0F, 0.0F, 0.0F );
        const auto M = Maths::FMat4x4f::LookAt( Eye, Maths::FVec3f( 5.0F, 0.0F, -1.0F ), Maths::FVec3f( 0.0F, 1.0F, 0.0F ) );

        /** Translation column must not be zero anymore. */
        const Float32 Mag = std::fabs( M[3].Data[0] ) + std::fabs( M[3].Data[1] ) + std::fabs( M[3].Data[2] );
        LUMEN_CHECK_TRUE( Mag > 0.5F );
    }

    /**
     *  operator*: matrix × matrix
     */

    LUMEN_TEST( Matrix_Mul, FourByFour_Float32_SIMDPath_IdentityIsNoOp )
    {
        const auto I = Maths::FMat4x4f::Identity();
        const auto M = Maths::FMat4x4f::Translate( Maths::FVec3f( 1.0F, 2.0F, 3.0F ) );

        const auto R1 = I * M;
        const auto R2 = M * I;

        LUMEN_CHECK_TRUE( Maths::IsEqual( R1, M ) );
        LUMEN_CHECK_TRUE( Maths::IsEqual( R2, M ) );
    }

    LUMEN_TEST( Matrix_Mul, FourByFour_Float32_SIMDPath_KnownValue )
    {
        /** A = translate(1,2,3), B = identity → A*B = A. */
        const auto A = Maths::FMat4x4f::Translate( Maths::FVec3f( 1.0F, 2.0F, 3.0F ) );
        const auto B = Maths::FMat4x4f::Identity();

        const auto R = A * B;

        LUMEN_CHECK_TRUE( std::fabs( R[3].Data[0] - 1.0F ) < 1.0E-5F );
        LUMEN_CHECK_TRUE( std::fabs( R[3].Data[1] - 2.0F ) < 1.0E-5F );
        LUMEN_CHECK_TRUE( std::fabs( R[3].Data[2] - 3.0F ) < 1.0E-5F );
    }

    LUMEN_TEST( Matrix_Mul, FourByFour_Float32_SIMDPath_Associative )
    {
        const auto A = Maths::FMat4x4f::Translate( Maths::FVec3f( 1.0F, 2.0F, 3.0F ) );
        const auto B = Maths::FMat4x4f::Scale( Maths::FVec3f( 2.0F, 3.0F, 4.0F ) );
        const auto C = Maths::FMat4x4f::RotateZ( Maths::HalfPi<Float32> * 0.5F );

        const auto ABC1 = A * ( B * C );
        const auto ABC2 = ( A * B ) * C;

        LUMEN_CHECK_TRUE( Maths::IsEqual( ABC1, ABC2, 1.0E-4F ) );
    }

    LUMEN_TEST( Matrix_Mul, TwoByTwo_Float64_ScalarPath )
    {
        /** Float64 avoids the SIMD branch (which would misbehave on a 2×2). */
        Maths::FMat2x2d A( 0.0 );
        A[0].Data[0] = 1.0;
        A[0].Data[1] = 2.0;
        A[1].Data[0] = 3.0;
        A[1].Data[1] = 4.0;

        Maths::FMat2x2d B( 0.0 );
        B[0].Data[0] = 5.0;
        B[0].Data[1] = 6.0;
        B[1].Data[0] = 7.0;
        B[1].Data[1] = 8.0;

        /**
         * Column-major multiplication: C[c][r] = sum_k A[k][r] * B[c][k]
         * C[0][0] = 1*5 + 3*6 = 5 + 18 = 23
         * C[0][1] = 2*5 + 4*6 = 10 + 24 = 34
         * C[1][0] = 1*7 + 3*8 = 7 + 24 = 31
         * C[1][1] = 2*7 + 4*8 = 14 + 32 = 46
         */
        const Maths::FMat2x2d R = A * B;

        LUMEN_CHECK_EQ( R[0].Data[0], 23.0 );
        LUMEN_CHECK_EQ( R[0].Data[1], 34.0 );
        LUMEN_CHECK_EQ( R[1].Data[0], 31.0 );
        LUMEN_CHECK_EQ( R[1].Data[1], 46.0 );
    }

    LUMEN_TEST( Matrix_Mul, TwoByThree_Times_ThreeByTwo_Float64 )
    {
        Maths::FMat2x3d A( 0.0 );
        A[0].Data[0] = 1.0;
        A[0].Data[1] = 2.0;
        A[1].Data[0] = 3.0;
        A[1].Data[1] = 4.0;
        A[2].Data[0] = 5.0;
        A[2].Data[1] = 6.0;

        Maths::FMat3x2d B( 0.0 );
        B[0].Data[0] = 7.0;
        B[0].Data[1] = 8.0;
        B[0].Data[2] = 9.0;
        B[1].Data[0] = 10.0;
        B[1].Data[1] = 11.0;
        B[1].Data[2] = 12.0;

        /** Result is 2×2. */
        const Maths::FMat2x2d R = A * B;

        /** R[0][0] = 1*7 + 3*8 + 5*9 = 7 + 24 + 45 = 76 */
        /** R[0][1] = 2*7 + 4*8 + 6*9 = 14 + 32 + 54 = 100 */
        /** R[1][0] = 1*10 + 3*11 + 5*12 = 10 + 33 + 60 = 103 */
        /** R[1][1] = 2*10 + 4*11 + 6*12 = 20 + 44 + 72 = 136 */
        LUMEN_CHECK_EQ( R[0].Data[0], 76.0 );
        LUMEN_CHECK_EQ( R[0].Data[1], 100.0 );
        LUMEN_CHECK_EQ( R[1].Data[0], 103.0 );
        LUMEN_CHECK_EQ( R[1].Data[1], 136.0 );
    }

    LUMEN_TEST( Matrix_Mul, ThreeByThree_Float64_KnownValue )
    {
        Maths::FMat3x3d A( 0.0 );
        Maths::FMat3x3d B( 0.0 );

        /** A = [[1,2,3],[4,5,6],[7,8,9]] in column-major. */
        A[0].Data[0] = 1.0;
        A[0].Data[1] = 4.0;
        A[0].Data[2] = 7.0;
        A[1].Data[0] = 2.0;
        A[1].Data[1] = 5.0;
        A[1].Data[2] = 8.0;
        A[2].Data[0] = 3.0;
        A[2].Data[1] = 6.0;
        A[2].Data[2] = 9.0;

        /** B = identity → A*B = A */
        B[0].Data[0] = 1.0;
        B[1].Data[1] = 1.0;
        B[2].Data[2] = 1.0;

        const auto R = A * B;
        LUMEN_CHECK_TRUE( R == A );
    }

    LUMEN_TEST( Matrix_Mul, TemporariesBindToConstRefOverload )
    {
        const auto A = Maths::FMat4x4f::Translate( Maths::FVec3f( 1.0F, 0.0F, 0.0F ) );
        const auto B = Maths::FMat4x4f::Translate( Maths::FVec3f( 0.0F, 1.0F, 0.0F ) );

        const auto LvalueTimesRvalue = A * Maths::FMat4x4f::Translate( Maths::FVec3f( 0.0F, 1.0F, 0.0F ) );
        const auto RvalueTimesLvalue = Maths::FMat4x4f::Translate( Maths::FVec3f( 1.0F, 0.0F, 0.0F ) ) * B;
        const auto RvalueTimesRvalue = Maths::FMat4x4f::Translate( Maths::FVec3f( 1.0F, 0.0F, 0.0F ) ) *
                                       Maths::FMat4x4f::Translate( Maths::FVec3f( 0.0F, 1.0F, 0.0F ) );

        LUMEN_CHECK_TRUE( Maths::IsEqual( LvalueTimesRvalue, RvalueTimesLvalue ) );
        LUMEN_CHECK_TRUE( Maths::IsEqual( RvalueTimesLvalue, RvalueTimesRvalue ) );
    }

    /**
     *  operator*: matrix × scalar
     */

    LUMEN_TEST( Matrix_ScalarDiv, SubnormalScalarDividesDirectly )
    {
        /** Reciprocal multiplication would compute 1/denorm_min = inf and poison the diagonal. */
        const Float32 Denorm = std::numeric_limits<Float32>::denorm_min();
        const auto R         = ( Maths::FMat4x4f::Identity() * Denorm ) / Denorm;

        LUMEN_CHECK_EQ( R[0].Data[0], 1.0F );
        LUMEN_CHECK_EQ( R[1].Data[1], 1.0F );
    }

    LUMEN_TEST( Matrix_ScalarMul, FourByFour_Float32_SIMDPath )
    {
        const auto M = Maths::FMat4x4f::Identity();
        const auto R = M * 2.0F;

        LUMEN_CHECK_EQ( R[0].Data[0], 2.0F );
        LUMEN_CHECK_EQ( R[1].Data[1], 2.0F );
        LUMEN_CHECK_EQ( R[2].Data[2], 2.0F );
        LUMEN_CHECK_EQ( R[3].Data[3], 2.0F );
        LUMEN_CHECK_EQ( R[0].Data[1], 0.0F );
    }

    LUMEN_TEST( Matrix_ScalarMul, TwoByTwo_Float64_ScalarPath )
    {
        Maths::FMat2x2d M( 0.0 );
        M[0].Data[0] = 1.0;
        M[0].Data[1] = 2.0;
        M[1].Data[0] = 3.0;
        M[1].Data[1] = 4.0;

        const auto R = M * 2.5;

        LUMEN_CHECK_EQ( R[0].Data[0], 2.5 );
        LUMEN_CHECK_EQ( R[0].Data[1], 5.0 );
        LUMEN_CHECK_EQ( R[1].Data[0], 7.5 );
        LUMEN_CHECK_EQ( R[1].Data[1], 10.0 );
    }

    LUMEN_TEST( Matrix_ScalarMul, ThreeByThree_Float64 )
    {
        Maths::FMat3x3d M( 0.0 );
        M[0].Data[0] = 1.0;
        M[1].Data[1] = 1.0;
        M[2].Data[2] = 1.0;

        const auto R = M * 3.0;

        LUMEN_CHECK_EQ( R[0].Data[0], 3.0 );
        LUMEN_CHECK_EQ( R[1].Data[1], 3.0 );
        LUMEN_CHECK_EQ( R[2].Data[2], 3.0 );
    }

    LUMEN_TEST( Matrix_ScalarMul, NonSquare_Float64 )
    {
        Maths::FMat2x3d M( 0.0 );
        for ( USize C = 0; C < 3; ++C )
        {
            for ( USize R = 0; R < 2; ++R )
            {
                M[C].Data[R] = static_cast<Float64>( ( C * 10 ) + R );
            }
        }

        const auto R = M * 2.0;

        for ( USize C = 0; C < 3; ++C )
        {
            for ( USize Row = 0; Row < 2; ++Row )
            {
                LUMEN_CHECK_EQ( R[C].Data[Row], M[C].Data[Row] * 2.0 );
            }
        }
    }

    LUMEN_TEST( Matrix_ScalarMul, ZeroScalarZeroesMatrix )
    {
        const auto M = Maths::FMat4x4f::Identity();
        const auto R = M * 0.0F;

        for ( USize C = 0; C < 4; ++C )
        {
            for ( USize Row = 0; Row < 4; ++Row )
            {
                LUMEN_CHECK_EQ( R[C].Data[Row], 0.0F );
            }
        }
    }

    /**
     *  TransformAABB: tight box around the 8 transformed corners
     */

    LUMEN_TEST( TransformAABB, IdentityPreservesBox )
    {
        const Maths::FVec3f LocalMin( -1.0F, -2.0F, -3.0F );
        const Maths::FVec3f LocalMax( 1.0F, 2.0F, 3.0F );
        const auto Transform = Maths::FMat4x4f::Identity();

        const Maths::FAabb3f Out = Maths::TransformAABB( Maths::FAabb3f{ .Min = LocalMin, .Max = LocalMax }, Transform );

        LUMEN_CHECK_TRUE(
            Maths::IsEqual( ( Maths::FMat4x4f::Identity() * 0.0F ) + 0.0F, Maths::FMat4x4f( 0.0F ), 1.0E-6F ) ); /** sanity */
        LUMEN_CHECK_TRUE( Maths::IsEqual( Out.Min.X, -1.0F ) );
        LUMEN_CHECK_TRUE( Maths::IsEqual( Out.Min.Y, -2.0F ) );
        LUMEN_CHECK_TRUE( Maths::IsEqual( Out.Min.Z, -3.0F ) );
        LUMEN_CHECK_TRUE( Maths::IsEqual( Out.Max.X, 1.0F ) );
        LUMEN_CHECK_TRUE( Maths::IsEqual( Out.Max.Y, 2.0F ) );
        LUMEN_CHECK_TRUE( Maths::IsEqual( Out.Max.Z, 3.0F ) );
    }

    LUMEN_TEST( TransformAABB, TranslationShiftsBox )
    {
        const Maths::FVec3f LocalMin( -1.0F, -1.0F, -1.0F );
        const Maths::FVec3f LocalMax( 1.0F, 1.0F, 1.0F );
        const auto Transform = Maths::FMat4x4f::Translate( Maths::FVec3f( 10.0F, 20.0F, 30.0F ) );

        const Maths::FAabb3f Out = Maths::TransformAABB( Maths::FAabb3f{ .Min = LocalMin, .Max = LocalMax }, Transform );

        LUMEN_CHECK_TRUE( Maths::IsEqual( Out.Min.X, 9.0F ) );
        LUMEN_CHECK_TRUE( Maths::IsEqual( Out.Min.Y, 19.0F ) );
        LUMEN_CHECK_TRUE( Maths::IsEqual( Out.Min.Z, 29.0F ) );
        LUMEN_CHECK_TRUE( Maths::IsEqual( Out.Max.X, 11.0F ) );
        LUMEN_CHECK_TRUE( Maths::IsEqual( Out.Max.Y, 21.0F ) );
        LUMEN_CHECK_TRUE( Maths::IsEqual( Out.Max.Z, 31.0F ) );
    }

    LUMEN_TEST( TransformAABB, UniformScaleScalesBox )
    {
        const Maths::FVec3f LocalMin( -1.0F, -2.0F, -3.0F );
        const Maths::FVec3f LocalMax( 1.0F, 2.0F, 3.0F );
        const auto Transform = Maths::FMat4x4f::Scale( Maths::FVec3f( 2.0F, 2.0F, 2.0F ) );

        const Maths::FAabb3f Out = Maths::TransformAABB( Maths::FAabb3f{ .Min = LocalMin, .Max = LocalMax }, Transform );

        LUMEN_CHECK_TRUE( Maths::IsEqual( Out.Min.X, -2.0F ) );
        LUMEN_CHECK_TRUE( Maths::IsEqual( Out.Min.Y, -4.0F ) );
        LUMEN_CHECK_TRUE( Maths::IsEqual( Out.Min.Z, -6.0F ) );
        LUMEN_CHECK_TRUE( Maths::IsEqual( Out.Max.X, 2.0F ) );
        LUMEN_CHECK_TRUE( Maths::IsEqual( Out.Max.Y, 4.0F ) );
        LUMEN_CHECK_TRUE( Maths::IsEqual( Out.Max.Z, 6.0F ) );
    }

    LUMEN_TEST( TransformAABB, NonUniformScale )
    {
        const Maths::FVec3f LocalMin( -1.0F, -1.0F, -1.0F );
        const Maths::FVec3f LocalMax( 1.0F, 1.0F, 1.0F );
        const auto Transform = Maths::FMat4x4f::Scale( Maths::FVec3f( 2.0F, 3.0F, 4.0F ) );

        const Maths::FAabb3f Out = Maths::TransformAABB( Maths::FAabb3f{ .Min = LocalMin, .Max = LocalMax }, Transform );

        LUMEN_CHECK_TRUE( Maths::IsEqual( Out.Min.X, -2.0F ) );
        LUMEN_CHECK_TRUE( Maths::IsEqual( Out.Min.Y, -3.0F ) );
        LUMEN_CHECK_TRUE( Maths::IsEqual( Out.Min.Z, -4.0F ) );
        LUMEN_CHECK_TRUE( Maths::IsEqual( Out.Max.X, 2.0F ) );
        LUMEN_CHECK_TRUE( Maths::IsEqual( Out.Max.Y, 3.0F ) );
        LUMEN_CHECK_TRUE( Maths::IsEqual( Out.Max.Z, 4.0F ) );
    }

    LUMEN_TEST( TransformAABB, QuarterTurnExpandsBox )
    {
        /** A cube [-1,1]^3 rotated 45° about Z grows along X and Y. */
        const Float32 Angle  = Maths::Pi<Float32> / 4.0F;
        const auto Transform = Maths::FMat4x4f::RotateZ( Angle );

        const Maths::FAabb3f Out = Maths::TransformAABB(
            Maths::FAabb3f{ .Min = Maths::FVec3f( -1.0F, -1.0F, -1.0F ), .Max = Maths::FVec3f( 1.0F, 1.0F, 1.0F ) }, Transform );

        /** Half-extent along X/Y is now sqrt(2), ~1.414. */
        const Float32 Sqrt2 = std::numbers::sqrt2_v<Float32>;
        LUMEN_CHECK_TRUE( Maths::IsEqual( std::fabs( Out.Min.X ), Sqrt2, 1.0E-4F ) );
        LUMEN_CHECK_TRUE( Maths::IsEqual( std::fabs( Out.Max.X ), Sqrt2, 1.0E-4F ) );
        LUMEN_CHECK_TRUE( Maths::IsEqual( std::fabs( Out.Min.Y ), Sqrt2, 1.0E-4F ) );
        LUMEN_CHECK_TRUE( Maths::IsEqual( std::fabs( Out.Max.Y ), Sqrt2, 1.0E-4F ) );
    }

    LUMEN_TEST( TransformAABB, BoxMustContainAllEightCorners )
    {
        /** Ground truth: transform every corner directly, then min/max. */
        const Maths::FVec3f LocalMin( -1.0F, -2.0F, -3.0F );
        const Maths::FVec3f LocalMax( 1.0F, 2.0F, 3.0F );

        const auto Transform = Maths::FMat4x4f::RotateX( 0.3F ) * Maths::FMat4x4f::RotateY( 0.7F ) *
                               Maths::FMat4x4f::Scale( Maths::FVec3f( 2.0F, 0.5F, 1.5F ) ) *
                               Maths::FMat4x4f::Translate( Maths::FVec3f( 4.0F, -2.0F, 1.0F ) );

        /** Enumerate all 8 corners. */
        const Maths::FVec3f Corners[8] = {
            { LocalMin.X, LocalMin.Y, LocalMin.Z }, { LocalMax.X, LocalMin.Y, LocalMin.Z },
            { LocalMin.X, LocalMax.Y, LocalMin.Z }, { LocalMax.X, LocalMax.Y, LocalMin.Z },
            { LocalMin.X, LocalMin.Y, LocalMax.Z }, { LocalMax.X, LocalMin.Y, LocalMax.Z },
            { LocalMin.X, LocalMax.Y, LocalMax.Z }, { LocalMax.X, LocalMax.Y, LocalMax.Z },
        };

        Maths::FVec3f ExpectedMin( std::numeric_limits<Float32>::max() );
        Maths::FVec3f ExpectedMax( -std::numeric_limits<Float32>::max() );

        for ( const auto &Corner : Corners )
        {
            const Maths::FVec3f C = Maths::FVec3f(
                ( Transform[0].X * Corner.X ) + ( Transform[1].X * Corner.Y ) + ( Transform[2].X * Corner.Z ) + Transform[3].X,
                ( Transform[0].Y * Corner.X ) + ( Transform[1].Y * Corner.Y ) + ( Transform[2].Y * Corner.Z ) + Transform[3].Y,
                ( Transform[0].Z * Corner.X ) + ( Transform[1].Z * Corner.Y ) + ( Transform[2].Z * Corner.Z ) + Transform[3].Z );

            ExpectedMin.X = Maths::Min( ExpectedMin.X, C.X );
            ExpectedMin.Y = Maths::Min( ExpectedMin.Y, C.Y );
            ExpectedMin.Z = Maths::Min( ExpectedMin.Z, C.Z );
            ExpectedMax.X = Maths::Max( ExpectedMax.X, C.X );
            ExpectedMax.Y = Maths::Max( ExpectedMax.Y, C.Y );
            ExpectedMax.Z = Maths::Max( ExpectedMax.Z, C.Z );
        }

        const Maths::FAabb3f Out = Maths::TransformAABB( Maths::FAabb3f{ .Min = LocalMin, .Max = LocalMax }, Transform );

        LUMEN_CHECK_TRUE( Maths::IsEqual( Out.Min.X, ExpectedMin.X, 1.0E-3F ) );
        LUMEN_CHECK_TRUE( Maths::IsEqual( Out.Min.Y, ExpectedMin.Y, 1.0E-3F ) );
        LUMEN_CHECK_TRUE( Maths::IsEqual( Out.Min.Z, ExpectedMin.Z, 1.0E-3F ) );
        LUMEN_CHECK_TRUE( Maths::IsEqual( Out.Max.X, ExpectedMax.X, 1.0E-3F ) );
        LUMEN_CHECK_TRUE( Maths::IsEqual( Out.Max.Y, ExpectedMax.Y, 1.0E-3F ) );
        LUMEN_CHECK_TRUE( Maths::IsEqual( Out.Max.Z, ExpectedMax.Z, 1.0E-3F ) );
    }

    LUMEN_TEST( TransformAABB, DegenerateBoxIsPoint )
    {
        const Maths::FVec3f P( 1.0F, 2.0F, 3.0F );
        const auto Transform = Maths::FMat4x4f::Translate( Maths::FVec3f( 10.0F, 20.0F, 30.0F ) );

        const Maths::FAabb3f Out = Maths::TransformAABB( Maths::FAabb3f{ .Min = P, .Max = P }, Transform );

        LUMEN_CHECK_TRUE( Maths::IsEqual( Out.Min.X, 11.0F ) );
        LUMEN_CHECK_TRUE( Maths::IsEqual( Out.Min.Y, 22.0F ) );
        LUMEN_CHECK_TRUE( Maths::IsEqual( Out.Min.Z, 33.0F ) );
        LUMEN_CHECK_TRUE( Maths::IsEqual( Out.Max.X, 11.0F ) );
        LUMEN_CHECK_TRUE( Maths::IsEqual( Out.Max.Y, 22.0F ) );
        LUMEN_CHECK_TRUE( Maths::IsEqual( Out.Max.Z, 33.0F ) );
    }

    LUMEN_TEST( Matrix_Access, RowColumnOperator )
    {
        const auto M = Maths::FMat4x4f::Translate( Maths::FVec3f( 10.0F, 20.0F, 30.0F ) );

        LUMEN_CHECK_TRUE( Maths::IsEqual( M( 0, 3 ), 10.0F ) );
        LUMEN_CHECK_TRUE( Maths::IsEqual( M( 1, 3 ), 20.0F ) );
        LUMEN_CHECK_TRUE( Maths::IsEqual( M( 2, 3 ), 30.0F ) );
        LUMEN_CHECK_TRUE( Maths::IsEqual( M( 0, 0 ), 1.0F ) );
        LUMEN_CHECK_TRUE( Maths::IsEqual( M( 3, 0 ), 0.0F ) );
    }

    LUMEN_TEST( Matrix_Ctor, ColumnPack )
    {
        const Maths::FMat3x3f M{ Maths::FVec3f( 1.0F, 2.0F, 3.0F ), Maths::FVec3f( 4.0F, 5.0F, 6.0F ),
                                 Maths::FVec3f( 7.0F, 8.0F, 9.0F ) };

        LUMEN_CHECK_TRUE( Maths::IsEqual( M[0].Z, 3.0F ) );
        LUMEN_CHECK_TRUE( Maths::IsEqual( M( 2, 1 ), 6.0F ) );
        LUMEN_CHECK_TRUE( Maths::IsEqual( M( 0, 2 ), 7.0F ) );
    }

    LUMEN_TEST( Matrix_Ops, SubtractionCompoundsAndScalarLeft )
    {
        Maths::FMat4x4f B = ( Maths::FMat4x4f::Identity() * 3.0F ) - Maths::FMat4x4f::Identity();
        LUMEN_CHECK_TRUE( Maths::IsEqual( B( 0, 0 ), 2.0F ) );

        B -= Maths::FMat4x4f::Identity();
        LUMEN_CHECK_TRUE( Maths::IsEqual( B( 1, 1 ), 1.0F ) );

        B *= 5.0F;
        LUMEN_CHECK_TRUE( Maths::IsEqual( B( 2, 2 ), 5.0F ) );

        B /= 5.0F;
        LUMEN_CHECK_TRUE( Maths::IsEqual( B( 3, 3 ), 1.0F ) );

        const Maths::FMat4x4f Negated = -Maths::FMat4x4f::Identity();
        LUMEN_CHECK_TRUE( Maths::IsEqual( Negated( 0, 0 ), -1.0F ) );

        const Maths::FMat4x4f ScaledLeft = 2.0F * Maths::FMat4x4f::Identity();
        LUMEN_CHECK_TRUE( Maths::IsEqual( ScaledLeft( 0, 0 ), 2.0F ) );

        const Maths::FMat4x4f Halved = Maths::FMat4x4f::Identity() / 2.0F;
        LUMEN_CHECK_TRUE( Maths::IsEqual( Halved( 0, 0 ), 0.5F, 1.0E-6F ) );

        const Maths::FMat4x4f Shifted = Maths::FMat4x4f::Identity() - 1.0F;
        LUMEN_CHECK_TRUE( Maths::IsEqual( Shifted( 0, 0 ), 0.0F ) );
        LUMEN_CHECK_TRUE( Maths::IsEqual( Shifted( 1, 0 ), -1.0F ) );
    }

    LUMEN_TEST( Matrix_Constexpr, MatMulAndAccessInConstantEvaluation )
    {
        constexpr Maths::FMat4x4f Identity = Maths::FMat4x4f::Identity();
        constexpr Maths::FMat4x4f Product  = Identity * Identity;
        static_assert( Product( 1, 1 ) == 1.0F );
        static_assert( Product( 0, 1 ) == 0.0F );

        constexpr Maths::FVec4f Mapped = Identity * Maths::FVec4f{ 1.0F, 2.0F, 3.0F, 4.0F };
        static_assert( Mapped.Data[1] == 2.0F );
    }

    LUMEN_TEST( Matrix_Mul, TwoByTwo_Float32_ScalarPath )
    {
        /** Float32 2×2 used to take the SIMD path and corrupt the heap; the dispatch
         *  fix (Rows==4 && Inner==4 && Columns==4) routes it to the scalar fallback. */
        Maths::FMat2x2f A( 0.0F );
        A[0].Data[0] = 1.0F;
        A[0].Data[1] = 2.0F;
        A[1].Data[0] = 3.0F;
        A[1].Data[1] = 4.0F;

        Maths::FMat2x2f B( 0.0F );
        B[0].Data[0] = 5.0F;
        B[0].Data[1] = 6.0F;
        B[1].Data[0] = 7.0F;
        B[1].Data[1] = 8.0F;

        /** Same known values as the Float64 variant. */
        const Maths::FMat2x2f R = A * B;

        LUMEN_CHECK_EQ( R[0].Data[0], 23.0F );
        LUMEN_CHECK_EQ( R[0].Data[1], 34.0F );
        LUMEN_CHECK_EQ( R[1].Data[0], 31.0F );
        LUMEN_CHECK_EQ( R[1].Data[1], 46.0F );
    }

    LUMEN_TEST( Matrix_Mul, ThreeByThree_Float32_ScalarPath )
    {
        Maths::FMat3x3f A( 0.0F );
        A[0].Data[0] = 1.0F;
        A[0].Data[1] = 4.0F;
        A[0].Data[2] = 7.0F;
        A[1].Data[0] = 2.0F;
        A[1].Data[1] = 5.0F;
        A[1].Data[2] = 8.0F;
        A[2].Data[0] = 3.0F;
        A[2].Data[1] = 6.0F;
        A[2].Data[2] = 9.0F;

        Maths::FMat3x3f B = Maths::FMat3x3f::Identity();

        const auto R = A * B;
        LUMEN_CHECK_TRUE( R == A );
    }

    LUMEN_TEST( Matrix_AsBytes, ViewsContiguousColumnStorage )
    {
        const Maths::FMat4x4f Matrix  = Maths::FMat4x4f::Translate( Maths::FVec3f( 1.0F, 2.0F, 3.0F ) );
        const TSpan<const Byte> Bytes = Maths::AsBytes( Matrix );

        LUMEN_CHECK_EQ( Bytes.size(), sizeof( Matrix ) );
        LUMEN_CHECK_TRUE( Bytes.data() == reinterpret_cast<const Byte *>( &Matrix ) );

        for ( USize ColumnIndex = 0ULL; ColumnIndex < 4ULL; ++ColumnIndex )
        {
            for ( USize RowIndex = 0ULL; RowIndex < 4ULL; ++RowIndex )
            {
                Float32 Scalar     = 0.0F;
                const USize Offset = ( ColumnIndex * 4ULL + RowIndex ) * sizeof( Float32 );
                std::memcpy( &Scalar, Bytes.data() + Offset, sizeof( Scalar ) );
                LUMEN_CHECK_EQ( Scalar, Matrix[ColumnIndex].Data[RowIndex] );
            }
        }

        const Maths::FMat2x3d Wide{};
        const TSpan<const Byte> WideBytes = Maths::AsBytes( Wide );
        LUMEN_CHECK_EQ( WideBytes.size(), sizeof( Wide ) );
    }

    /**
     *  operator*: matrix × vector
     */

    LUMEN_TEST( Matrix_MulVec, IdentityIsNoOp )
    {
        const Maths::FVec4f V( 1.0F, 2.0F, 3.0F, 4.0F );
        const Maths::FVec4f R = Maths::FMat4x4f::Identity() * V;

        LUMEN_CHECK_TRUE( R == V );
    }

    LUMEN_TEST( Matrix_MulVec, ScaleFourByFour )
    {
        const auto M = Maths::FMat4x4f::Scale( Maths::FVec3f( 2.0F, 3.0F, 4.0F ) );
        const Maths::FVec4f V( 1.0F, 1.0F, 1.0F, 1.0F );
        const Maths::FVec4f R = M * V;

        LUMEN_CHECK_EQ( R.X, 2.0F );
        LUMEN_CHECK_EQ( R.Y, 3.0F );
        LUMEN_CHECK_EQ( R.Z, 4.0F );
        LUMEN_CHECK_EQ( R.W, 1.0F );
    }

    LUMEN_TEST( Matrix_MulVec, ThreeByThreeKnownValue )
    {
        Maths::FMat3x3f M( 0.0F );
        M[0].Data[0] = 1.0F;
        M[0].Data[1] = 4.0F;
        M[0].Data[2] = 7.0F;
        M[1].Data[0] = 2.0F;
        M[1].Data[1] = 5.0F;
        M[1].Data[2] = 8.0F;
        M[2].Data[0] = 3.0F;
        M[2].Data[1] = 6.0F;
        M[2].Data[2] = 9.0F;

        /** Row-wise: (1*1 + 2*1 + 3*1, 4 + 5 + 6, 7 + 8 + 9) = (6, 15, 24). */
        const Maths::FVec3f R = M * Maths::FVec3f( 1.0F, 1.0F, 1.0F );

        LUMEN_CHECK_EQ( R.X, 6.0F );
        LUMEN_CHECK_EQ( R.Y, 15.0F );
        LUMEN_CHECK_EQ( R.Z, 24.0F );
    }

    /**
     *  Determinant3 / Cofactor3 / transforms
     */

    LUMEN_TEST( Matrix_Determinant3, IdentityIsOne )
    {
        LUMEN_CHECK_TRUE( Maths::IsEqual( Maths::Determinant3( Maths::FMat4x4f::Identity() ), 1.0F ) );
    }

    LUMEN_TEST( Matrix_Determinant3, ScaleProduct )
    {
        const auto M = Maths::FMat4x4f::Scale( Maths::FVec3f( 2.0F, 3.0F, 4.0F ) );

        LUMEN_CHECK_TRUE( Maths::IsEqual( Maths::Determinant3( M ), 24.0F ) );
    }

    LUMEN_TEST( Matrix_Determinant3, MirrorIsNegative )
    {
        const auto M = Maths::FMat4x4f::Scale( Maths::FVec3f( -1.0F, 1.0F, 1.0F ) );

        LUMEN_CHECK_TRUE( Maths::IsEqual( Maths::Determinant3( M ), -1.0F ) );
    }

    LUMEN_TEST( Matrix_Determinant3, TranslationDoesNotContribute )
    {
        const auto M = Maths::FMat4x4f::Translate( Maths::FVec3f( 10.0F, 20.0F, 30.0F ) ) *
                       Maths::FMat4x4f::Scale( Maths::FVec3f( 2.0F, 2.0F, 2.0F ) );

        LUMEN_CHECK_TRUE( Maths::IsEqual( Maths::Determinant3( M ), 8.0F ) );
    }

    LUMEN_TEST( Matrix_Cofactor3, IdentityIsIdentity )
    {
        const Maths::FMat3x3f Expected = Maths::FMat3x3f::Identity();
        const Maths::FMat3x3f R        = Maths::Cofactor3( Maths::FMat4x4f::Identity() );

        LUMEN_CHECK_TRUE( R == Expected );
    }

    LUMEN_TEST( Matrix_Cofactor3, ScaleDiagonal )
    {
        /** Cofactors of diag(2,3,4) are the pairwise products (12, 8, 6). */
        const auto M            = Maths::FMat4x4f::Scale( Maths::FVec3f( 2.0F, 3.0F, 4.0F ) );
        const Maths::FMat3x3f R = Maths::Cofactor3( M );

        LUMEN_CHECK_EQ( R[0].Data[0], 12.0F );
        LUMEN_CHECK_EQ( R[1].Data[1], 8.0F );
        LUMEN_CHECK_EQ( R[2].Data[2], 6.0F );
        LUMEN_CHECK_EQ( R[0].Data[1], 0.0F );
        LUMEN_CHECK_EQ( R[1].Data[0], 0.0F );
    }

    LUMEN_TEST( Matrix_TransformPoint, ScaleThenTranslate )
    {
        const auto M = Maths::FMat4x4f::Translate( Maths::FVec3f( 10.0F, 20.0F, 30.0F ) ) *
                       Maths::FMat4x4f::Scale( Maths::FVec3f( 2.0F, 2.0F, 2.0F ) );

        const Maths::FVec3f R = Maths::TransformPoint( M, Maths::FVec3f( 1.0F, 1.0F, 1.0F ) );

        LUMEN_CHECK_TRUE( Maths::IsEqual( R.X, 12.0F ) );
        LUMEN_CHECK_TRUE( Maths::IsEqual( R.Y, 22.0F ) );
        LUMEN_CHECK_TRUE( Maths::IsEqual( R.Z, 32.0F ) );
    }

    LUMEN_TEST( Matrix_TransformDirection, TranslationIgnored )
    {
        const auto M = Maths::FMat4x4f::Translate( Maths::FVec3f( 10.0F, 20.0F, 30.0F ) ) *
                       Maths::FMat4x4f::Scale( Maths::FVec3f( 2.0F, 3.0F, 4.0F ) );

        const Maths::FVec3f R = Maths::TransformDirection( M, Maths::FVec3f( 1.0F, 1.0F, 1.0F ) );

        LUMEN_CHECK_TRUE( Maths::IsEqual( R.X, 2.0F ) );
        LUMEN_CHECK_TRUE( Maths::IsEqual( R.Y, 3.0F ) );
        LUMEN_CHECK_TRUE( Maths::IsEqual( R.Z, 4.0F ) );
    }

    LUMEN_TEST( Matrix_TransformNormal, NonUniformScale )
    {
        /** Scale x by 2: the x-normal's cofactor is 1*1, divided by det 2 -> 0.5 along x. */
        const auto M          = Maths::FMat4x4f::Scale( Maths::FVec3f( 2.0F, 1.0F, 1.0F ) );
        const Maths::FVec3f R = Maths::TransformNormal( M, Maths::FVec3f( 1.0F, 1.0F, 0.0F ) );

        LUMEN_CHECK_TRUE( Maths::IsEqual( R.X, 0.5F ) );
        LUMEN_CHECK_TRUE( Maths::IsEqual( R.Y, 1.0F ) );
        LUMEN_CHECK_TRUE( Maths::IsEqual( R.Z, 0.0F ) );
    }

    LUMEN_TEST( Matrix_TransformNormal, ZeroDeterminantReturnsInput )
    {
        const Maths::FVec3f Normal( 1.0F, 2.0F, 3.0F );
        const Maths::FVec3f R = Maths::TransformNormal( Maths::FMat4x4f( 0.0F ), Normal );

        LUMEN_CHECK_TRUE( R == Normal );
    }

    /**
     *  Non-const element write, integral spot checks, mirror transforms, consteval parity
     */

    LUMEN_TEST( Matrix_Access, NonConstRowColumnWriteReadsBackEverywhere )
    {
        Maths::FMat4x4f M = Maths::FMat4x4f::Identity();

        /** operator()(row, col) non-const write, read back through operator[], GetRow and (row, col). */
        M( 1, 2 ) = 42.0F;
        LUMEN_CHECK_EQ( M[2].Data[1], 42.0F );
        LUMEN_CHECK_EQ( M.GetRow( 1 ).Data[2], 42.0F );
        LUMEN_CHECK_EQ( M( 1, 2 ), 42.0F );

        /** The returned reference aliases the storage. */
        Float32 &Element = M( 0, 3 );
        Element          = -5.0F;
        LUMEN_CHECK_EQ( M[3].Data[0], -5.0F );
        LUMEN_CHECK_EQ( M.GetRow( 0 ).Data[3], -5.0F );

        /** operator[] non-const whole-column write, read back through (row, col) and GetRow. */
        M[0] = Maths::FVec4f( 7.0F, 8.0F, 9.0F, 10.0F );
        LUMEN_CHECK_EQ( M( 0, 0 ), 7.0F );
        LUMEN_CHECK_EQ( M( 3, 0 ), 10.0F );
        LUMEN_CHECK_EQ( M.GetRow( 3 ).Data[0], 10.0F );
        LUMEN_CHECK_EQ( M.GetRow( 0 ).Data[0], 7.0F );

        /** Const reads see the same cells through both operators. */
        const Maths::FMat4x4f &ConstM = M;
        LUMEN_CHECK_EQ( ConstM( 1, 2 ), 42.0F );
        LUMEN_CHECK_EQ( ConstM[2].Data[1], 42.0F );
        LUMEN_CHECK_EQ( ConstM.GetRow( 1 )[2], 42.0F );
    }

    LUMEN_TEST( Matrix_IntOps, TwoByTwoKnownValues )
    {
        /** Rows [[1,2],[3,4]] and [[5,6],[7,8]] built through (row, col). */
        Maths::FMat2x2i A( 0 );
        A( 0, 0 ) = 1;
        A( 1, 0 ) = 3;
        A( 0, 1 ) = 2;
        A( 1, 1 ) = 4;

        Maths::FMat2x2i B( 0 );
        B( 0, 0 ) = 5;
        B( 1, 0 ) = 7;
        B( 0, 1 ) = 6;
        B( 1, 1 ) = 8;

        const Maths::FMat2x2i Product = A * B;
        LUMEN_CHECK_EQ( Product( 0, 0 ), 19 );
        LUMEN_CHECK_EQ( Product( 0, 1 ), 22 );
        LUMEN_CHECK_EQ( Product( 1, 0 ), 43 );
        LUMEN_CHECK_EQ( Product( 1, 1 ), 50 );

        LUMEN_CHECK_EQ( ( A + B )( 1, 1 ), 12 );
        LUMEN_CHECK_EQ( ( A - B )( 0, 0 ), -4 );
        LUMEN_CHECK_EQ( ( -A )( 0, 1 ), -2 );
        LUMEN_CHECK_TRUE( ( A * 3 ) == ( 3 * A ) );
        LUMEN_CHECK_EQ( ( A * 3 )( 1, 1 ), 12 );

        /** Integral scalar division truncates per element: rows [[1,2],[3,4]] / 2 = [[0,1],[1,2]]. */
        const Maths::FMat2x2i Halved = A / 2;
        LUMEN_CHECK_EQ( Halved( 0, 0 ), 0 );
        LUMEN_CHECK_EQ( Halved( 0, 1 ), 1 );
        LUMEN_CHECK_EQ( Halved( 1, 0 ), 1 );
        LUMEN_CHECK_EQ( Halved( 1, 1 ), 2 );

        Maths::FMat2x2i Compound = A;
        Compound += B;
        LUMEN_CHECK_EQ( Compound( 0, 0 ), 6 );
        Compound -= B;
        LUMEN_CHECK_TRUE( Compound == A );
        Compound *= 4;
        LUMEN_CHECK_EQ( Compound( 1, 1 ), 16 );
        Compound /= 4;
        LUMEN_CHECK_TRUE( Compound == A );

        const Maths::FVec2i Mapped = A * Maths::FVec2i( 1, 1 );
        LUMEN_CHECK_EQ( Mapped.X, 3 );
        LUMEN_CHECK_EQ( Mapped.Y, 7 );

        LUMEN_CHECK_TRUE( Maths::FMat3x3i::Identity() == Maths::FMat3x3i( 1 ) );
        LUMEN_CHECK_FALSE( Maths::FMat2x2u::Identity() == Maths::FMat2x2u( 0 ) );
    }

    LUMEN_TEST( Matrix_IsEqual, EpsilonAndIntegralPolicies )
    {
        const Maths::FMat2x2f Zero( 0.0F );
        Maths::FMat2x2f Tiny = Zero;
        Tiny( 0, 0 )         = 1.0E-7F;

        /** Default epsilon is Float32 epsilon (~1.19e-7): 1e-7 passes, a tighter bound fails. */
        LUMEN_CHECK_TRUE( Maths::IsEqual( Zero, Tiny ) );
        LUMEN_CHECK_FALSE( Maths::IsEqual( Zero, Tiny, 1.0E-8F ) );
        LUMEN_CHECK_TRUE( Maths::IsEqual( Zero, Zero ) );

        /** Integral matrices compare exactly; the epsilon parameter is ignored. */
        const Maths::FMat2x2i IntZero( 0 );
        Maths::FMat2x2i IntOne = IntZero;
        IntOne( 1, 1 )         = 1;
        LUMEN_CHECK_FALSE( Maths::IsEqual( IntZero, IntOne, 100 ) );
        LUMEN_CHECK_TRUE( Maths::IsEqual( IntZero, IntZero, 0 ) );
    }

    LUMEN_TEST( Matrix_Cofactor3, DenseKnownMatrix )
    {
        /** Rows [1 2 3] / [0 1 4] / [5 6 0] (det = 1), so the cofactor matrix is
         *  [-24 20 -5] / [18 -15 4] / [5 -4 1] by rows. */
        Maths::FMat4x4f M = Maths::FMat4x4f::Identity();
        M( 0, 0 )         = 1.0F;
        M( 0, 1 )         = 2.0F;
        M( 0, 2 )         = 3.0F;
        M( 1, 0 )         = 0.0F;
        M( 1, 1 )         = 1.0F;
        M( 1, 2 )         = 4.0F;
        M( 2, 0 )         = 5.0F;
        M( 2, 1 )         = 6.0F;
        M( 2, 2 )         = 0.0F;

        LUMEN_CHECK_EQ( Maths::Determinant3( M ), 1.0F );

        const Maths::FMat3x3f Cofactor = Maths::Cofactor3( M );
        LUMEN_CHECK_EQ( Cofactor( 0, 0 ), -24.0F );
        LUMEN_CHECK_EQ( Cofactor( 0, 1 ), 20.0F );
        LUMEN_CHECK_EQ( Cofactor( 0, 2 ), -5.0F );
        LUMEN_CHECK_EQ( Cofactor( 1, 0 ), 18.0F );
        LUMEN_CHECK_EQ( Cofactor( 1, 1 ), -15.0F );
        LUMEN_CHECK_EQ( Cofactor( 1, 2 ), 4.0F );
        LUMEN_CHECK_EQ( Cofactor( 2, 0 ), 5.0F );
        LUMEN_CHECK_EQ( Cofactor( 2, 1 ), -4.0F );
        LUMEN_CHECK_EQ( Cofactor( 2, 2 ), 1.0F );

        /** det == 1, so TransformNormal is exactly the cofactor acting on the normal. */
        const Maths::FVec3f Transformed = Maths::TransformNormal( M, Maths::FVec3f( 1.0F, 0.0F, 0.0F ) );
        LUMEN_CHECK_EQ( Transformed.X, -24.0F );
        LUMEN_CHECK_EQ( Transformed.Y, 18.0F );
        LUMEN_CHECK_EQ( Transformed.Z, 5.0F );
    }

    LUMEN_TEST( Matrix_TransformNormal, MirrorFlipsNormalComponent )
    {
        /** Mirror det = -1: cofactor diag(1,-1,-1) / det maps (1,0,0) to (-1,0,0). */
        const auto Mirror           = Maths::FMat4x4f::Scale( Maths::FVec3f( -1.0F, 1.0F, 1.0F ) );
        const Maths::FVec3f Flipped = Maths::TransformNormal( Mirror, Maths::FVec3f( 1.0F, 2.0F, 3.0F ) );
        LUMEN_CHECK_EQ( Flipped.X, -1.0F );
        LUMEN_CHECK_EQ( Flipped.Y, 2.0F );
        LUMEN_CHECK_EQ( Flipped.Z, 3.0F );

        /** Mirror plus non-uniform scale: diag cofactor (1,-2,-2) / det(-2) maps (1,1,0) to (-0.5,1,0). */
        const auto MirrorScale     = Maths::FMat4x4f::Scale( Maths::FVec3f( -2.0F, 1.0F, 1.0F ) );
        const Maths::FVec3f Scaled = Maths::TransformNormal( MirrorScale, Maths::FVec3f( 1.0F, 1.0F, 0.0F ) );
        LUMEN_CHECK_EQ( Scaled.X, -0.5F );
        LUMEN_CHECK_EQ( Scaled.Y, 1.0F );
    }

    LUMEN_TEST( Matrix_MirrorTransforms, PointAndDirectionFollowMirroring )
    {
        const auto Mirror = Maths::FMat4x4f::Translate( Maths::FVec3f( 10.0F, 0.0F, 0.0F ) ) *
                            Maths::FMat4x4f::Scale( Maths::FVec3f( -1.0F, 2.0F, 1.0F ) );

        const Maths::FVec3f Point = Maths::TransformPoint( Mirror, Maths::FVec3f( 1.0F, 1.0F, 1.0F ) );
        LUMEN_CHECK_EQ( Point.X, 9.0F );
        LUMEN_CHECK_EQ( Point.Y, 2.0F );

        const Maths::FVec3f Direction = Maths::TransformDirection( Mirror, Maths::FVec3f( 1.0F, 1.0F, 0.0F ) );
        LUMEN_CHECK_EQ( Direction.X, -1.0F );
        LUMEN_CHECK_EQ( Direction.Y, 2.0F );
        LUMEN_CHECK_EQ( Direction.Z, 0.0F );
    }

    LUMEN_TEST( Matrix_ConstexprParity, MatMulMatchesRuntimeExactly )
    {
        /** Documented claim: consteval takes the scalar loop, runtime the SIMD fast path (FMat4x4f),
         *  and both agree exactly on integer-valued matrices. Regression coverage: Translate/Scale
         *  read .Data[i] (the active union member) so they are constant-evaluable; reading the
         *  inactive .X/.Y/.Z members made GCC reject them in constant expressions. */
        constexpr Maths::FMat4x4f ConstTranslate = Maths::FMat4x4f::Translate( Maths::FVec3f( 1.0F, 2.0F, 3.0F ) );
        constexpr Maths::FMat4x4f ConstScale     = Maths::FMat4x4f::Scale( Maths::FVec3f( 2.0F, 3.0F, 4.0F ) );
        constexpr Maths::FMat4x4f ConstProduct   = ConstTranslate * ConstScale;
        constexpr Maths::FMat4x4f ConstScaled    = ConstProduct * Float32{ 5 };

        static_assert( ConstProduct( 0, 0 ) == 2.0F );
        static_assert( ConstProduct( 1, 1 ) == 3.0F );
        static_assert( ConstProduct( 2, 2 ) == 4.0F );
        static_assert( ConstProduct( 0, 3 ) == 1.0F );
        static_assert( ConstProduct( 1, 3 ) == 2.0F );
        static_assert( ConstProduct( 2, 3 ) == 3.0F );
        static_assert( ConstScaled( 0, 3 ) == 5.0F );

        const Maths::FMat4x4f RuntimeProduct = Maths::FMat4x4f::Translate( Maths::FVec3f( 1.0F, 2.0F, 3.0F ) ) *
                                               Maths::FMat4x4f::Scale( Maths::FVec3f( 2.0F, 3.0F, 4.0F ) );
        LUMEN_CHECK_TRUE( RuntimeProduct == ConstProduct );
        LUMEN_CHECK_TRUE( ( RuntimeProduct * Float32{ 5 } ) == ConstScaled );

        constexpr Maths::FMat3x3d Const3x3Product = Maths::FMat3x3d::Identity() * Maths::FMat3x3d( 7.0 );
        static_assert( Const3x3Product( 2, 2 ) == 7.0 );
        LUMEN_CHECK_TRUE( ( Maths::FMat3x3d::Identity() * Maths::FMat3x3d( 7.0 ) ) == Const3x3Product );
    }

    /** Factory-availability probes (dependent, so unsatisfied constraints yield false). */
    template <typename MatType>
    concept CHasIdentityFactory = requires { MatType::Identity(); };
    template <typename MatType>
    concept CHasTranslateFactory = requires { MatType::Translate( Maths::FVec3f{} ); };
    template <typename MatType>
    concept CHasScaleFactory = requires { MatType::Scale( Maths::FVec3f{} ); };
    template <typename MatType>
    concept CHasRotateXFactory = requires { MatType::RotateX( Float32{} ); };
    template <typename MatType>
    concept CHasPerspectiveFactory = requires { MatType::Perspective( Float32{}, Float32{}, Float32{}, Float32{} ); };
    template <typename MatType>
    concept CHasOrthographicFactory = requires { MatType::Orthographic( Float32{}, Float32{}, Float32{}, Float32{} ); };
    template <typename MatType>
    concept CHasLookAtFactory = requires { MatType::LookAt( Maths::FVec3f{}, Maths::FVec3f{}, Maths::FVec3f{} ); };

    /* */

    LUMEN_TEST( Matrix_Aliases, IntegralAndUnsignedShapesExist )
    {
        static_assert( Concepts::CIsSame<Maths::FMat2x3i, Maths::TMatrix<Int32, 2, 3>> );
        static_assert( Concepts::CIsSame<Maths::FMat3x4i, Maths::TMatrix<Int32, 3, 4>> );
        static_assert( Concepts::CIsSame<Maths::FMat4x4i, Maths::TMatrix<Int32, 4, 4>> );
        static_assert( Concepts::CIsSame<Maths::FMat2x2u, Maths::TMatrix<UInt32, 2, 2>> );
        static_assert( Concepts::CIsSame<Maths::FMat3x2u, Maths::TMatrix<UInt32, 3, 2>> );
        static_assert( Concepts::CIsSame<Maths::FMat4x4u, Maths::TMatrix<UInt32, 4, 4>> );
        static_assert( Concepts::CIsSame<Maths::FMat2x3f, Maths::TMatrix<Float32, 2, 3>> );
        static_assert( Concepts::CIsSame<Maths::FMat3x4f, Maths::TMatrix<Float32, 3, 4>> );
        static_assert( Concepts::CIsSame<Maths::FMat2x3d, Maths::TMatrix<Float64, 2, 3>> );
        static_assert( Concepts::CIsSame<Maths::FMat3x4d, Maths::TMatrix<Float64, 3, 4>> );

        /** Factories exist only where their requires-clauses say: Identity needs square,
         *  the transform builders need 4x4. Probed through dependent concepts (a
         *  non-dependent requires-expression is a hard error instead of false). */
        static_assert( not CHasIdentityFactory<Maths::FMat2x3f> );
        static_assert( CHasIdentityFactory<Maths::FMat3x3f> );
        static_assert( not CHasTranslateFactory<Maths::FMat3x3f> );
        static_assert( not CHasScaleFactory<Maths::FMat3x3f> );
        static_assert( not CHasRotateXFactory<Maths::FMat3x3f> );
        static_assert( not CHasPerspectiveFactory<Maths::FMat3x3f> );
        static_assert( not CHasOrthographicFactory<Maths::FMat3x3f> );
        static_assert( not CHasLookAtFactory<Maths::FMat3x3f> );
        static_assert( CHasTranslateFactory<Maths::FMat4x4f> );
    }

} // namespace

} // namespace Lumen
