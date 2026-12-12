/**
 * @file PathTracingCamera.cpp
 * @brief Implements camera basis extraction from snapshot view/projection matrices.
 */

#include <Renderer/PathTracing/PathTracingCamera.hpp>

#include <Maths/Matrix.hpp>
#include <Maths/Scalar.hpp>

/**
 * Private
 */

namespace
{

constexpr Lumen::Float32 MinViewDeterminant  = 1.0e-12F;
constexpr Lumen::Float32 MinProjectionScale  = 1.0e-6F;
constexpr Lumen::Float32 DefaultCameraAspect = 1.0F;
constexpr Lumen::Float32 DefaultTanHalfFovY  = 1.0F;

/* */

[[nodiscard]] Lumen::Maths::FVec3f ExtractCameraPosition ( const Lumen::Maths::FMat4x4f &InView,
                                                           const Lumen::Maths::FVec3f &InRight,
                                                           const Lumen::Maths::FVec3f &InUp,
                                                           const Lumen::Maths::FVec3f &InForward ) noexcept
{
    const Lumen::Maths::FVec3f Translation{ InView( 0ULL, 3ULL ), InView( 1ULL, 3ULL ), InView( 2ULL, 3ULL ) };
    const Lumen::Float32 Determinant = Lumen::Maths::Determinant3( InView );

    Lumen::Maths::FVec3f Position{};
    if ( Lumen::Maths::Abs( Determinant ) > MinViewDeterminant )
    {
        const Lumen::Maths::FMat3x3f Cofactor = Lumen::Maths::Cofactor3( InView );
        Position                              = Lumen::Maths::FVec3f{ -Cofactor[0ULL].Dot( Translation ) / Determinant,
                                                                      -Cofactor[1ULL].Dot( Translation ) / Determinant,
                                                                      -Cofactor[2ULL].Dot( Translation ) / Determinant };
    }
    else
    {
        Position = -( InRight * Translation.X + InUp * Translation.Y - InForward * Translation.Z );
    }

    return Position.IsFinite() ? Position : Lumen::Maths::FVec3f{};
}

} // namespace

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

    const Float32 ScaleX = Maths::Abs( Projection( 0ULL, 0ULL ) );
    const Float32 ScaleY = Maths::Abs( Projection( 1ULL, 1ULL ) );
    const Float32 SafeFallback =
        ( Maths::IsFinite( InFallbackAspect ) and InFallbackAspect > 0.0F ) ? InFallbackAspect : DefaultCameraAspect;
    const Float32 TanHalfFovY =
        ( Maths::IsFinite( ScaleY ) and ScaleY > MinProjectionScale ) ? ( 1.0F / ScaleY ) : DefaultTanHalfFovY;
    const Float32 AspectRatio = ( Maths::IsFinite( ScaleX ) and ScaleX > MinProjectionScale and Maths::IsFinite( ScaleY ) and
                                  ScaleY > MinProjectionScale )
                                    ? ( ScaleY / ScaleX )
                                    : SafeFallback;

    return FPTCameraParams{
        .Position     = ExtractCameraPosition( View, Right, Up, Forward ),
        .TanHalfFovY  = TanHalfFovY,
        .Forward      = Forward,
        .AspectRatio  = AspectRatio,
        .Right        = Right,
        .PaddingRight = 0.0F,
        .Up           = Up,
        .PaddingUp    = 0.0F,
    };
}
