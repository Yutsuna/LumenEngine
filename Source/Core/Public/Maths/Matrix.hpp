/**
 * @file Matrix.hpp
 * @brief Lumen column-major matrix
 */

#pragma once

#include <Core/CoreTypes.hpp>

#include <Concepts/ConvertibleTo.hpp>

#include <CoreExport.hpp>
#include <Maths/Scalar.hpp>
#include <Maths/Vec.hpp>
#include <Memory/Span.hpp>

namespace Lumen
{

namespace Maths
{

    namespace Concepts
    {

        template <USize Rows, USize Columns>
        concept CMatrixDimension = Rows > 0 and Rows <= 4 and Columns > 0 and Columns <= 4;

        template <USize Rows, USize Columns>
        concept CSquareMatrix = CMatrixDimension<Rows, Columns> and ( Rows == Columns );

    } // namespace Concepts

    /**
     * @struct TMatrix
     * @brief A column-major matrix template
     * @tparam Type The scalar type (Float32, Float64...)
     * @tparam Rows Number of rows
     * @tparam Columns Number of columns
     */
    template <typename Type, USize Rows, USize Columns>
        requires Concepts::CMatrixDimension<Rows, Columns>
    struct TMatrix final
    {
    public:

        using ColumnType = TVec<Type, Rows>;
        using RowType    = TVec<Type, Columns>;

    private:

        ColumnType Data[Columns];

    public:

        constexpr TMatrix () noexcept = default;

        constexpr TMatrix ( const Type &Scalar ) noexcept;
        constexpr TMatrix ( const ColumnType ( &InColumns )[Columns] ) noexcept;

        /**
         * @brief Constructs from exactly Columns column vectors, in column order.
         * @details Prefer this over the C-array constructor at call sites that build each column inline,
         *          e.g. TMatrix<Type, 3, 3>{ col0, col1, col2 }.
         */
        template <typename... TColumns>
            requires( sizeof...( TColumns ) == Columns and ( Lumen::Concepts::CConvertibleTo<TColumns, ColumnType> and ... ) )
        constexpr TMatrix( TColumns &&...InColumns ) noexcept;

        constexpr TMatrix ( const TMatrix &Other ) noexcept = default;
        constexpr TMatrix ( TMatrix &&Other ) noexcept      = default;

        constexpr TMatrix &operator=( const TMatrix &Other ) noexcept = default;
        constexpr TMatrix &operator=( TMatrix &&Other ) noexcept      = default;

        constexpr ColumnType &operator[]( USize ColumnIndex ) noexcept;
        constexpr const ColumnType &operator[]( USize ColumnIndex ) const noexcept;

        /** @brief Element access by (row, column): (*this)(Row, Column) is Data[Column][Row]. Indices are unchecked in release
         * (asserted in debug). */
        constexpr Type &operator()( USize RowIndex, USize ColumnIndex ) noexcept;
        constexpr const Type &operator()( USize RowIndex, USize ColumnIndex ) const noexcept;

        [[nodiscard]] constexpr RowType GetRow ( USize RowIndex ) const noexcept;

        constexpr TMatrix &operator+=( const TMatrix &Other ) noexcept;
        constexpr TMatrix &operator-=( const TMatrix &Other ) noexcept;
        constexpr TMatrix &operator*=( const Type Scalar ) noexcept;
        constexpr TMatrix &operator/=( const Type Scalar ) noexcept;

        constexpr Bool operator==( const TMatrix &Other ) const noexcept;
        constexpr Bool operator!=( const TMatrix &Other ) const noexcept;

        [[nodiscard]] static constexpr TMatrix Identity () noexcept
            requires Concepts::CSquareMatrix<Rows, Columns>;

        [[nodiscard]] static constexpr TMatrix<Type, 4, 4> Translate ( const TVec<Type, 3> &InTranslation ) noexcept
            requires( Rows == 4 and Columns == 4 );

        [[nodiscard]] static constexpr TMatrix<Type, 4, 4> Scale ( const TVec<Type, 3> &InScale ) noexcept
            requires( Rows == 4 and Columns == 4 );

        [[nodiscard]] static constexpr TMatrix<Type, 4, 4> RotateX ( Type InAngleRadians ) noexcept
            requires( Rows == 4 and Columns == 4 );

        [[nodiscard]] static constexpr TMatrix<Type, 4, 4> RotateY ( Type InAngleRadians ) noexcept
            requires( Rows == 4 and Columns == 4 );

        [[nodiscard]] static constexpr TMatrix<Type, 4, 4> RotateZ ( Type InAngleRadians ) noexcept
            requires( Rows == 4 and Columns == 4 );

        /** @pre 0 < InFieldOfViewRadians < Pi, InAspectRatio > 0 and 0 < InNearPlane < InFarPlane (asserted in debug). Classic GL
         * right-handed perspective, depth in [-1, 1]. */
        [[nodiscard]] static constexpr TMatrix<Type, 4, 4>
        Perspective ( Type InFieldOfViewRadians, Type InAspectRatio, Type InNearPlane, Type InFarPlane ) noexcept
            requires( Rows == 4 and Columns == 4 );

        /** @pre InWidth and InHeight are non-zero and InNearPlane != InFarPlane (asserted in debug). Classic GL right-handed
         * orthographic, depth in [-1, 1]. */
        [[nodiscard]] static constexpr TMatrix<Type, 4, 4>
        Orthographic ( Type InWidth, Type InHeight, Type InNearPlane, Type InFarPlane ) noexcept
            requires( Rows == 4 and Columns == 4 );

        /** @pre InEye != InTarget and InUp is not parallel to (InTarget - InEye) (asserted in debug); violating either collapses
         * the basis to zero. */
        [[nodiscard]] static constexpr TMatrix<Type, 4, 4>
        LookAt ( const TVec<Type, 3> &InEye, const TVec<Type, 3> &InTarget, const TVec<Type, 3> &InUp ) noexcept
            requires( Rows == 4 and Columns == 4 );
    };

    /**
     * Operators
     */

    template <typename Type, USize Rows, USize Inner, USize Columns>
    [[nodiscard]] constexpr TMatrix<Type, Rows, Columns> operator*( const TMatrix<Type, Rows, Inner> &Left,
                                                                    const TMatrix<Type, Inner, Columns> &Right ) noexcept;

    template <typename Type, USize Rows, USize Columns>
    [[nodiscard]] constexpr TMatrix<Type, Rows, Columns> operator*( const TMatrix<Type, Rows, Columns> &Left,
                                                                    const Type Scalar ) noexcept;

    template <typename Type, USize Rows, USize Columns>
    [[nodiscard]] constexpr TMatrix<Type, Rows, Columns> operator*( const Type Scalar,
                                                                    const TMatrix<Type, Rows, Columns> &Right ) noexcept;

    template <typename Type, USize Rows, USize Columns>
    [[nodiscard]] constexpr TMatrix<Type, Rows, Columns> operator/( const TMatrix<Type, Rows, Columns> &Left,
                                                                    const Type Scalar ) noexcept;

    template <typename Type, USize Rows, USize Columns>
    [[nodiscard]] constexpr TMatrix<Type, Rows, Columns> operator+( const TMatrix<Type, Rows, Columns> &Left,
                                                                    const TMatrix<Type, Rows, Columns> &Right ) noexcept;

    template <typename Type, USize Rows, USize Columns>
    [[nodiscard]] constexpr TMatrix<Type, Rows, Columns> operator-( const TMatrix<Type, Rows, Columns> &Left,
                                                                    const TMatrix<Type, Rows, Columns> &Right ) noexcept;

    template <typename Type, USize Rows, USize Columns>
    [[nodiscard]] constexpr TMatrix<Type, Rows, Columns> operator+( const TMatrix<Type, Rows, Columns> &Left,
                                                                    const Type Scalar ) noexcept;

    template <typename Type, USize Rows, USize Columns>
    [[nodiscard]] constexpr TMatrix<Type, Rows, Columns> operator-( const TMatrix<Type, Rows, Columns> &Left,
                                                                    const Type Scalar ) noexcept;

    template <typename Type, USize Rows, USize Columns>
    [[nodiscard]] constexpr TMatrix<Type, Rows, Columns> operator-( const TMatrix<Type, Rows, Columns> &Operand ) noexcept;

    /**
     * @brief Multiplies a matrix by a column vector: result row i is the dot product of row i with InVector.
     * @param Left The matrix on the left of the product.
     * @param InVector The column vector on the right of the product.
     * @return The transformed vector, one component per matrix row.
     */
    template <typename Type, USize Rows, USize Columns>
    [[nodiscard]] constexpr TVec<Type, Rows> operator*( const TMatrix<Type, Rows, Columns> &Left,
                                                        const TVec<Type, Columns> &InVector ) noexcept;

    /**
     * Aliases
     * @details FMatRxC is R **rows** by C **columns** (column-major storage), the transpose naming of GLM's
     *          glm::matCxR (C columns by R rows): FMat2x3 here is 2 rows x 3 columns, glm::mat2x3 is the
     *          opposite shape. Check the shape before porting code between the two.
     */

    using FMat2x2d = Maths::TMatrix<Float64, 2, 2>;
    using FMat2x3d = Maths::TMatrix<Float64, 2, 3>;
    using FMat3x2d = Maths::TMatrix<Float64, 3, 2>;
    using FMat3x3d = Maths::TMatrix<Float64, 3, 3>;
    using FMat3x4d = Maths::TMatrix<Float64, 3, 4>;
    using FMat4x4d = Maths::TMatrix<Float64, 4, 4>;

    using FMat2x2f = Maths::TMatrix<Float32, 2, 2>;
    using FMat2x3f = Maths::TMatrix<Float32, 2, 3>;
    using FMat3x2f = Maths::TMatrix<Float32, 3, 2>;
    using FMat3x3f = Maths::TMatrix<Float32, 3, 3>;
    using FMat3x4f = Maths::TMatrix<Float32, 3, 4>;
    using FMat4x4f = Maths::TMatrix<Float32, 4, 4>;

    using FMat2x2i = Maths::TMatrix<Int32, 2, 2>;
    using FMat2x3i = Maths::TMatrix<Int32, 2, 3>;
    using FMat3x2i = Maths::TMatrix<Int32, 3, 2>;
    using FMat3x3i = Maths::TMatrix<Int32, 3, 3>;
    using FMat3x4i = Maths::TMatrix<Int32, 3, 4>;
    using FMat4x4i = Maths::TMatrix<Int32, 4, 4>;

    using FMat2x2u = Maths::TMatrix<UInt32, 2, 2>;
    using FMat2x3u = Maths::TMatrix<UInt32, 2, 3>;
    using FMat3x2u = Maths::TMatrix<UInt32, 3, 2>;
    using FMat3x3u = Maths::TMatrix<UInt32, 3, 3>;
    using FMat3x4u = Maths::TMatrix<UInt32, 3, 4>;
    using FMat4x4u = Maths::TMatrix<UInt32, 4, 4>;

    /**
     * @brief Returns a read-only byte view over a matrix's contiguous column-major storage.
     * @details The view borrows the matrix: it stays valid only while the matrix outlives it and is not
     *          mutated through another alias. Intended for uploading the matrix to a GPU constant buffer.
     *          Warning: the packed layout differs from GLSL std140/std430 for non-square and 3x3 matrices
     *          (FMat3x3f is 36 packed bytes here, std140 pads each column to a vec4 for 48 bytes) — only
     *          FMat4x4-style square power-of-two layouts upload verbatim.
     */
    template <typename Type, USize Rows, USize Columns>
        requires Concepts::CMatrixDimension<Rows, Columns>
    [[nodiscard]] constexpr TSpan<const Byte> AsBytes ( const TMatrix<Type, Rows, Columns> &InMatrix ) noexcept;

    /**
     * @brief Determinant of the upper-left 3x3 block of a 4x4 matrix (its sign drives winding flips).
     * @param InMatrix The 4x4 matrix whose upper-left 3x3 block is measured.
     * @return The 3x3 determinant.
     */
    template <typename Type> [[nodiscard]] constexpr Type Determinant3 ( const TMatrix<Type, 4, 4> &InMatrix ) noexcept;

    /**
     * @brief Cofactor matrix of the upper-left 3x3 block of a 4x4 matrix.
     * @details Equals transpose(inverse3x3) * det3x3, so transforming a normal by this matrix and
     *          dividing by Determinant3 yields the inverse-transpose transform without an inverse.
     * @param InMatrix The 4x4 matrix whose upper-left 3x3 block is measured.
     * @return The 3x3 cofactor matrix, in the same column-major layout.
     */
    template <typename Type>
    [[nodiscard]] constexpr TMatrix<Type, 3, 3> Cofactor3 ( const TMatrix<Type, 4, 4> &InMatrix ) noexcept;

    /**
     * @brief Transforms a point by a 4x4 matrix, treating it as a homogeneous point with w = 1.
     * @details No perspective divide is performed: callers pass affine matrices.
     * @param InMatrix The transform to apply.
     * @param InPoint The point to transform.
     * @return The transformed point.
     */
    template <typename Type>
    [[nodiscard]] constexpr TVec<Type, 3> TransformPoint ( const TMatrix<Type, 4, 4> &InMatrix,
                                                           const TVec<Type, 3> &InPoint ) noexcept;

    /**
     * @brief Transforms a direction by a 4x4 matrix, treating it as a homogeneous vector with w = 0.
     * @details The translation column does not contribute; no normalization is performed.
     * @param InMatrix The transform to apply.
     * @param InDirection The direction to transform.
     * @return The transformed direction.
     */
    template <typename Type>
    [[nodiscard]] constexpr TVec<Type, 3> TransformDirection ( const TMatrix<Type, 4, 4> &InMatrix,
                                                               const TVec<Type, 3> &InDirection ) noexcept;

    /**
     * @brief Transforms a normal by the inverse-transpose rule: normalize-free cofactor transform.
     * @details Computes Cofactor3(InMatrix) * InNormal / Determinant3(InMatrix), which keeps the
     *          result perpendicular under non-uniform scale and mirrors. A zero determinant returns
     *          InNormal unchanged; callers own the fallback policy for degenerate transforms.
     * @param InMatrix The transform whose upper-left 3x3 block is inverted-transposed.
     * @param InNormal The normal to transform.
     * @return The transformed normal (not normalized), or InNormal when the determinant is zero.
     */
    template <typename Type>
    [[nodiscard]] constexpr TVec<Type, 3> TransformNormal ( const TMatrix<Type, 4, 4> &InMatrix,
                                                            const TVec<Type, 3> &InNormal ) noexcept;

    template <typename Type, USize TRow, USize TColumn>
    [[nodiscard]] constexpr Bool IsEqual ( const TMatrix<Type, TRow, TColumn> &MatA,
                                           const TMatrix<Type, TRow, TColumn> &MatB,
                                           Type InEpsilon = Epsilon<Type> ) noexcept;

} // namespace Maths

} // namespace Lumen

#include "Inline/Matrix.inl"
