/**
 * @file ShadowCascades.cpp
 * @brief Implements the placement of the sun shadow cascades.
 */

#include <Renderer/Raster/ShadowCascades.hpp>

#include <Maths/Scalar.hpp>

#include <cmath>

/**
 * Private
 */

namespace
{

/** @brief Weight of the logarithmic split against the uniform one: close cascades stay fine, far ones stay long. */
constexpr Lumen::Float32 LogarithmicSplitWeight = 0.75F;
/** @brief Texels kept free around a slice besides twice the filter radius: the normal offset and the snapping. */
constexpr Lumen::Float32 CascadeBorderTexels = 3.0F;

/* */

/** @brief Far distance of the slice that ends at the given fraction of the split range. */
Lumen::Float32 SplitDistance ( const Lumen::Float32 InNear, const Lumen::Float32 InFar, const Lumen::Float32 InFraction ) noexcept
{
    const Lumen::Float32 Logarithmic = InNear * std::pow( InFar / InNear, InFraction );
    const Lumen::Float32 Uniform     = InNear + ( InFar - InNear ) * InFraction;
    return Uniform + ( Logarithmic - Uniform ) * LogarithmicSplitWeight;
}

} // namespace

/**
 * Public
 */

Lumen::Raster::FShadowCascades Lumen::Raster::BuildShadowCascades ( const Lighting::FCameraParams &InCamera,
                                                                    const Float32 InNearPlane,
                                                                    const Maths::FVec3f &InSunDirection,
                                                                    const FShadowSettings &InSettings ) noexcept
{
    FShadowCascades Result;
    if ( not InSettings.bEnabled )
    {
        return Result;
    }

    const Maths::FVec3f Sun = InSunDirection.NormalizeOr( { 0.0F, 1.0F, 0.0F } );
    const Maths::FVec3f Reference =
        Maths::Abs( Sun.Y ) < 0.99F ? Maths::FVec3f{ 0.0F, 1.0F, 0.0F } : Maths::FVec3f{ 1.0F, 0.0F, 0.0F };
    const Maths::FVec3f Right = Reference.Cross( Sun ).NormalizeOr( { 1.0F, 0.0F, 0.0F } );
    const Maths::FVec3f Up    = Sun.Cross( Right );

    Result.Count               = InSettings.Cascades;
    Result.Params.LightRight   = Right;
    Result.Params.LightUp      = Up;
    Result.Params.Distance     = InSettings.Distance;
    Result.Params.FilterRadius = InSettings.FilterRadius;

    /**
     * INFO: Squared distance from the view axis to the corner of the view, at a depth of one.
     */
    const Float32 CornerSquared =
        InCamera.TanHalfFovY * InCamera.TanHalfFovY * ( 1.0F + InCamera.AspectRatio * InCamera.AspectRatio );
    const Float32 Far        = Maths::Max( InSettings.Distance, InNearPlane * 2.0F );
    const Float32 Resolution = static_cast<Float32>( InSettings.Resolution );
    const Float32 Border     = 2.0F * InSettings.FilterRadius + CascadeBorderTexels;

    Float32 SliceNear = InNearPlane;
    for ( UInt32 Index = 0U; Index < Result.Count; ++Index )
    {
        const Float32 SliceFar =
            SplitDistance( InNearPlane, Far, static_cast<Float32>( Index + 1U ) / static_cast<Float32>( Result.Count ) );

        /**
         * INFO: Smallest sphere around the slice: its center is on the view axis, never past the far side.
         */
        const Float32 CenterDepth = Maths::Min( SliceFar, 0.5F * ( SliceFar + SliceNear ) * ( 1.0F + CornerSquared ) );
        const Float32 Reach       = SliceFar - CenterDepth;
        const Float32 Radius      = Maths::Sqrt( Reach * Reach + SliceFar * SliceFar * CornerSquared );
        const Float32 HalfSide    = Radius * Resolution / ( Resolution - 2.0F * Border );
        const Float32 Texel       = 2.0F * HalfSide / Resolution;

        const Maths::FVec3f Center    = InCamera.Position + InCamera.Forward * CenterDepth;
        const Float32 X               = Maths::Floor( Center.Dot( Right ) / Texel ) * Texel;
        const Float32 Y               = Maths::Floor( Center.Dot( Up ) / Texel ) * Texel;
        const Float32 Z               = Center.Dot( Sun );
        Result.Params.Cascades[Index] = Maths::FVec4f{ X, Y, Z, HalfSide };

        /** NOTE: The shaders read this mapping back: [-1, 1] across the map, depth in [0, 1] toward the sun. */
        const Float32 Scale           = 1.0F / HalfSide;
        Maths::FMat4x4f Projection    = Maths::FMat4x4f::Identity();
        Projection( 0ULL, 0ULL )      = Right.X * Scale;
        Projection( 0ULL, 1ULL )      = Right.Y * Scale;
        Projection( 0ULL, 2ULL )      = Right.Z * Scale;
        Projection( 0ULL, 3ULL )      = -X * Scale;
        Projection( 1ULL, 0ULL )      = Up.X * Scale;
        Projection( 1ULL, 1ULL )      = Up.Y * Scale;
        Projection( 1ULL, 2ULL )      = Up.Z * Scale;
        Projection( 1ULL, 3ULL )      = -Y * Scale;
        Projection( 2ULL, 0ULL )      = Sun.X * 0.5F * Scale;
        Projection( 2ULL, 1ULL )      = Sun.Y * 0.5F * Scale;
        Projection( 2ULL, 2ULL )      = Sun.Z * 0.5F * Scale;
        Projection( 2ULL, 3ULL )      = 0.5F - Z * 0.5F * Scale;
        Result.ViewProjections[Index] = Projection;

        SliceNear = SliceFar;
    }
    return Result;
}
