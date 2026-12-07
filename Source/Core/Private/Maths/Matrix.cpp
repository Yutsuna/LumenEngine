/**
 * @file Matrix.cpp
 * @brief Implementation of the Matrix struct.
 */

#include <Maths/Matrix.hpp>

/**
 * Public
 */

void Lumen::Maths::TransformAABB (
    const FVec3f &LocalMin, const FVec3f &LocalMax, const FMat4x4f &Transform, FVec3f &OutWorldMin, FVec3f &OutWorldMax ) noexcept
{
    /**
     * INFO: Rows of the 3x3 block:
     *       Rows[Row].Data[Col] is Transform[Col].Data[Row],
     *       and its W component is the translation.
     */

    const FVec4f Rows[3] = { Transform.GetRow( 0 ), Transform.GetRow( 1 ), Transform.GetRow( 2 ) };
    const FVec3f T{ Rows[0].W, Rows[1].W, Rows[2].W };

    OutWorldMin = T;
    OutWorldMax = T;

    /**
     * INFO: Use Arvo's method to compute the transformed AABB.
     */

    for ( USize Col = 0; Col < 3; ++Col )
    {
        const Float32 A = Rows[0].Data[Col] * LocalMin.Data[Col];
        const Float32 B = Rows[0].Data[Col] * LocalMax.Data[Col];
        OutWorldMin.Data[0] += ( A < B ) ? A : B;
        OutWorldMax.Data[0] += ( A < B ) ? B : A;

        const Float32 C = Rows[1].Data[Col] * LocalMin.Data[Col];
        const Float32 D = Rows[1].Data[Col] * LocalMax.Data[Col];
        OutWorldMin.Data[1] += ( C < D ) ? C : D;
        OutWorldMax.Data[1] += ( C < D ) ? D : C;

        const Float32 E = Rows[2].Data[Col] * LocalMin.Data[Col];
        const Float32 F = Rows[2].Data[Col] * LocalMax.Data[Col];
        OutWorldMin.Data[2] += ( E < F ) ? E : F;
        OutWorldMax.Data[2] += ( E < F ) ? F : E;
    }
}
