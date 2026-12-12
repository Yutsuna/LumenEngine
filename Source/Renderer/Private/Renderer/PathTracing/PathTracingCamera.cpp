/**
 * @file PathTracingCamera.cpp
 * @brief Implements camera basis extraction from snapshot view/projection matrices.
 */

#include <Renderer/PathTracing/PathTracingCamera.hpp>

#include <Maths/Matrix.hpp>
#include <Maths/Scalar.hpp>

/**
 * Public
 */

Lumen::PathTracing::FPTCameraParams Lumen::PathTracing::ExtractCameraParams ( const FRenderCameraRecord *InCamera,
                                                                              const Float32 InFallbackAspect ) noexcept
{
    const Maths::FMat4x4f View       = InCamera != nullptr ? InCamera->View : Maths::FMat4x4f::Identity();
    const Maths::FMat4x4f Projection = InCamera != nullptr ? InCamera->Projection : Maths::FMat4x4f::Identity();

    const Maths::FVec3f Right = Maths::FVec3f{ View( 0ULL, 0ULL ), View( 0ULL, 1ULL ), View( 0ULL, 2ULL ) }.NormalizeOr(
        Maths::FVec3f{ 1.0F, 0.0F, 0.0F } );
    const Maths::FVec3f Up = Maths::FVec3f{ View( 1ULL, 0ULL ), View( 1ULL, 1ULL ), View( 1ULL, 2ULL ) }.NormalizeOr(
        Maths::FVec3f{ 0.0F, 1.0F, 0.0F } );
    const Maths::FVec3f Forward = Maths::FVec3f{ -View( 2ULL, 0ULL ), -View( 2ULL, 1ULL ), -View( 2ULL, 2ULL ) }.NormalizeOr(
        Maths::FVec3f{ 0.0F, 0.0F, -1.0F } );

    const Maths::FVec3f Translation{ View( 0ULL, 3ULL ), View( 1ULL, 3ULL ), View( 2ULL, 3ULL ) };
    Maths::FVec3f Position{};
    const Float32 Determinant = Maths::Determinant3( View );
    if ( Maths::Abs( Determinant ) > 1.0e-12F )
    {
        /**
         * INFO: Cofactor3 stores transpose(inverse3x3) * det3x3 in column-major layout, so column
         *       Index of Cofactor3 equals row Index of the adjugate (row Index of inverse3x3 * det3x3).
         */
        const Maths::FMat3x3f Cofactor = Maths::Cofactor3( View );
        Position =
            Maths::FVec3f{ -Cofactor[0ULL].Dot( Translation ) / Determinant, -Cofactor[1ULL].Dot( Translation ) / Determinant,
                           -Cofactor[2ULL].Dot( Translation ) / Determinant };
    }
    else
    {
        Position = -( Right * Translation.X + Up * Translation.Y - Forward * Translation.Z );
    }
    if ( not Position.IsFinite() ) [[unlikely]]
    {
        Position = {};
    }

    const Float32 ScaleX       = Maths::Abs( Projection( 0ULL, 0ULL ) );
    const Float32 ScaleY       = Maths::Abs( Projection( 1ULL, 1ULL ) );
    const Float32 SafeFallback = ( Maths::IsFinite( InFallbackAspect ) and InFallbackAspect > 0.0F ) ? InFallbackAspect : 1.0F;
    const Float32 TanHalfFovY  = ( Maths::IsFinite( ScaleY ) and ScaleY > 1.0e-6F ) ? ( 1.0F / ScaleY ) : 1.0F;
    const Float32 AspectRatio =
        ( Maths::IsFinite( ScaleX ) and ScaleX > 1.0e-6F and Maths::IsFinite( ScaleY ) and ScaleY > 1.0e-6F )
            ? ( ScaleY / ScaleX )
            : SafeFallback;

    return FPTCameraParams{
        .Position     = Position,
        .TanHalfFovY  = TanHalfFovY,
        .Forward      = Forward,
        .AspectRatio  = AspectRatio,
        .Right        = Right,
        .PaddingRight = 0.0F,
        .Up           = Up,
        .PaddingUp    = 0.0F,
    };
}
