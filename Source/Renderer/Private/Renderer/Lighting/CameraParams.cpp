/**
 * @file CameraParams.cpp
 * @brief Implements camera basis extraction from snapshot view/projection matrices.
 */

#include <Renderer/Lighting/CameraParams.hpp>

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
constexpr Lumen::Float32 DefaultNearPlane    = 0.1F;

/* */

/** @brief Orthonormal camera axes read from the view matrix rows. */
struct FCameraBasis
{
    Lumen::Maths::FVec3f Right{};
    Lumen::Maths::FVec3f Up{};
    Lumen::Maths::FVec3f Forward{};
};

/* */

/** @brief Normalized view rows as camera axes; Forward negates the third row because view space looks down -Z. */
FCameraBasis ExtractCameraBasis ( const Lumen::Maths::FMat4x4f &InView ) noexcept
{
    /**
     * INFO: Each axis falls back to its world axis when its row is degenerate, so primary rays keep a
     *       well-formed frame even from a collapsed view matrix. The shader re-derives Up from Right
     *       and Forward, so only Right and Forward are emitted; Up still serves position reconstruction.
     */

    const Lumen::Maths::FVec3f Right   = { InView( 0ULL, 0ULL ), InView( 0ULL, 1ULL ), InView( 0ULL, 2ULL ) };
    const Lumen::Maths::FVec3f Up      = { InView( 1ULL, 0ULL ), InView( 1ULL, 1ULL ), InView( 1ULL, 2ULL ) };
    const Lumen::Maths::FVec3f Forward = { -InView( 2ULL, 0ULL ), -InView( 2ULL, 1ULL ), -InView( 2ULL, 2ULL ) };

    return FCameraBasis{
        .Right   = Right.NormalizeOr( { 1.0F, 0.0F, 0.0F } ),
        .Up      = Up.NormalizeOr( { 0.0F, 1.0F, 0.0F } ),
        .Forward = Forward.NormalizeOr( { 0.0F, 0.0F, -1.0F } ),
    };
}

/* */

Lumen::Maths::FVec3f ExtractCameraPosition ( const Lumen::Maths::FMat4x4f &InView,
                                             const Lumen::Maths::FVec3f &InRight,
                                             const Lumen::Maths::FVec3f &InUp,
                                             const Lumen::Maths::FVec3f &InForward ) noexcept
{
    const Lumen::Maths::FVec3f Translation = { InView( 0ULL, 3ULL ), InView( 1ULL, 3ULL ), InView( 2ULL, 3ULL ) };
    const Lumen::Float32 Determinant       = Lumen::Maths::Determinant3( InView );

    /**
     * INFO: Above the determinant threshold, position is the exact inverse translation of the view
     *       matrix. Below it, the basis is treated as orthonormal and position is rebuilt from the
     *       basis axes and translation instead of dividing by a near-zero determinant.
     */

    Lumen::Maths::FVec3f Position{};
    if ( Lumen::Maths::Abs( Determinant ) > MinViewDeterminant )
    {
        const Lumen::Maths::FMat3x3f Cofactor = Lumen::Maths::Cofactor3( InView );
        Position                              = {
            -Cofactor[0ULL].Dot( Translation ) / Determinant,
            -Cofactor[1ULL].Dot( Translation ) / Determinant,
            -Cofactor[2ULL].Dot( Translation ) / Determinant,
        };
    }
    else
    {
        Position = -( InRight * Translation.X + InUp * Translation.Y - InForward * Translation.Z );
    }

    return Position.IsFinite() ? Position : Lumen::Maths::FVec3f{};
}

/* */

/** @brief Projection diagonal scale usable for perspective derivation: finite and above the threshold. */
Lumen::Bool IsUsableProjectionScale ( const Lumen::Float32 InScale ) noexcept
{
    return Lumen::Maths::IsFinite( InScale ) and InScale > MinProjectionScale;
}

/* */

/** @brief Perspective parameters derived from the projection diagonal scales. */
struct FProjectionParams
{
    Lumen::Float32 TanHalfFovY = DefaultTanHalfFovY;
    Lumen::Float32 AspectRatio = DefaultCameraAspect;
};

/* */

/** @brief Tan-half-FOV and aspect from the projection scales, with sanitized fallbacks when a scale is unusable. */
FProjectionParams ExtractProjectionParams ( const Lumen::Maths::FMat4x4f &InProjection,
                                            const Lumen::Float32 InFallbackAspect ) noexcept
{
    /**
     * INFO: The projection diagonal stores inverse focal scales, so TanHalfFovY inverts ScaleY and the
     *       aspect is their ratio. When a scale is unusable, fall back to the sanitized caller aspect
     *       (output size) and a unit tan-half-FOV so primary rays stay well-formed.
     */

    const Lumen::Float32 ScaleX = Lumen::Maths::Abs( InProjection( 0ULL, 0ULL ) );
    const Lumen::Float32 ScaleY = Lumen::Maths::Abs( InProjection( 1ULL, 1ULL ) );
    const Lumen::Float32 SafeFallback =
        ( Lumen::Maths::IsFinite( InFallbackAspect ) and InFallbackAspect > 0.0F ) ? InFallbackAspect : DefaultCameraAspect;

    return {
        .TanHalfFovY = IsUsableProjectionScale( ScaleY ) ? ( 1.0F / ScaleY ) : DefaultTanHalfFovY,
        .AspectRatio =
            ( IsUsableProjectionScale( ScaleX ) and IsUsableProjectionScale( ScaleY ) ) ? ( ScaleY / ScaleX ) : SafeFallback,
    };
}

} // namespace

/**
 * Public
 */

Lumen::Float32 Lumen::Lighting::ExtractNearPlane ( const FRenderCameraRecord *InCamera ) noexcept
{
    if ( InCamera == nullptr )
    {
        return DefaultNearPlane;
    }
    /** INFO: A perspective of depth [-w, w] has z row ( 0, 0, A, B ) with near = B / ( A - 1 ). */
    const Float32 Near = InCamera->Projection( 2ULL, 3ULL ) / ( InCamera->Projection( 2ULL, 2ULL ) - 1.0F );
    return Maths::IsFinite( Near ) and Near > 0.0F ? Near : DefaultNearPlane;
}

/* */

Lumen::Lighting::FCameraParams Lumen::Lighting::ExtractCameraParams ( const FRenderCameraRecord *InCamera,
                                                                      const Float32 InFallbackAspect ) noexcept
{
    /**
     * INFO: A missing camera snapshot falls back to identity view/projection (default camera at the
     *       origin looking down -Z), so callers never need a null branch of their own.
     */

    const Maths::FMat4x4f View               = InCamera != nullptr ? InCamera->View : Maths::FMat4x4f::Identity();
    const Maths::FMat4x4f Projection         = InCamera != nullptr ? InCamera->Projection : Maths::FMat4x4f::Identity();
    const FCameraBasis Basis                 = ExtractCameraBasis( View );
    const FProjectionParams ProjectionParams = ExtractProjectionParams( Projection, InFallbackAspect );

    return FCameraParams{
        .Position     = ExtractCameraPosition( View, Basis.Right, Basis.Up, Basis.Forward ),
        .TanHalfFovY  = ProjectionParams.TanHalfFovY,
        .Forward      = Basis.Forward,
        .AspectRatio  = ProjectionParams.AspectRatio,
        .Right        = Basis.Right,
        .PaddingRight = 0.0F,
    };
}
