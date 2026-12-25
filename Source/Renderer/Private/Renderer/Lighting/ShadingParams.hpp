/**
 * @file ShadingParams.hpp
 * @brief CPU mirror of the GLSL types the shared shading libraries read (modules/Shaders.md), used by every
 *        rendering technique.
 */

#pragma once

#include <Core/CoreTypes.hpp>
#include <Maths/Vec.hpp>

#include <cstddef>

namespace Lumen
{

namespace Lighting
{

    /**
     * @struct FCameraParams
     * @brief Pinhole camera; the shaders derive Up as Right x Forward.
     */
    struct FCameraParams final
    {
        Maths::FVec3f Position;
        Float32 TanHalfFovY = 0.0F;
        Maths::FVec3f Forward;
        Float32 AspectRatio = 1.0F;
        Maths::FVec3f Right;
        Float32 PaddingRight = 0.0F;
    };

    /**
     * @struct FSunParams
     * @brief Directional sun, as irradiance and the disc it covers.
     */
    struct FSunParams final
    {
        Maths::FVec3f Direction;
        Float32 CosAngularRadius = 1.0F;
        Maths::FVec3f Irradiance;
        Float32 SolidAngle = 0.0F;
    };

    /**
     * @struct FSkyParams
     * @brief Sky gradient radiance.
     */
    struct FSkyParams final
    {
        Maths::FVec3f ZenithRadiance;
        Float32 PaddingZenith = 0.0F;
        Maths::FVec3f HorizonRadiance;
        Float32 GroundScale = 1.0F;
    };

    /**
     * @struct FCloudParams
     * @brief Analytic cloud layer.
     */
    struct FCloudParams final
    {
        Float32 Altitude   = 0.0F;
        Float32 Thickness  = 0.0F;
        Float32 Density    = 0.0F;
        Float32 Coverage   = 0.0F;
        Float32 WindOffset = 0.0F;
        Float32 SeedOffset = 0.0F;
        /** Weight of the new cloud shadow over the one raster keeps; the path tracer keeps none. */
        Float32 ShadowWeight  = 1.0F;
        Float32 PaddingShadow = 0.0F;
    };

    /**
     * @struct FResolveParams
     * @brief Extent of the image shaded, its scale to the target and the exposure applied when presenting it.
     */
    struct FResolveParams final
    {
        Float32 InternalExtentX = 1.0F;
        Float32 InternalExtentY = 1.0F;
        Float32 RenderScale     = 1.0F;
        Float32 Exposure        = 1.0F;
    };

    /**
     * @struct FPackedSurface
     * @brief Principled surface as the shaders read it, 48 bytes.
     */
    struct FPackedSurface final
    {
        Maths::FVec3f BaseColor;
        Float32 Metallic = 0.0F;
        Maths::FVec3f Emission;
        Float32 EmissionStrength = 0.0F;
        Float32 Roughness        = 0.5F;
        Float32 Transmission     = 0.0F;
        Float32 Ior              = 1.5F;
        Float32 Clearcoat        = 0.0F;
    };

    static_assert( offsetof( FCameraParams, Position ) == 0ULL );
    static_assert( offsetof( FCameraParams, TanHalfFovY ) == 12ULL );
    static_assert( offsetof( FCameraParams, Forward ) == 16ULL );
    static_assert( offsetof( FCameraParams, AspectRatio ) == 28ULL );
    static_assert( offsetof( FCameraParams, Right ) == 32ULL );
    static_assert( sizeof( FCameraParams ) == 48ULL );

    static_assert( offsetof( FSunParams, Direction ) == 0ULL );
    static_assert( offsetof( FSunParams, CosAngularRadius ) == 12ULL );
    static_assert( offsetof( FSunParams, Irradiance ) == 16ULL );
    static_assert( offsetof( FSunParams, SolidAngle ) == 28ULL );
    static_assert( sizeof( FSunParams ) == 32ULL );

    static_assert( offsetof( FSkyParams, ZenithRadiance ) == 0ULL );
    static_assert( offsetof( FSkyParams, HorizonRadiance ) == 16ULL );
    static_assert( offsetof( FSkyParams, GroundScale ) == 28ULL );
    static_assert( sizeof( FSkyParams ) == 32ULL );

    static_assert( offsetof( FCloudParams, Altitude ) == 0ULL );
    static_assert( offsetof( FCloudParams, Thickness ) == 4ULL );
    static_assert( offsetof( FCloudParams, Density ) == 8ULL );
    static_assert( offsetof( FCloudParams, Coverage ) == 12ULL );
    static_assert( offsetof( FCloudParams, WindOffset ) == 16ULL );
    static_assert( offsetof( FCloudParams, SeedOffset ) == 20ULL );
    static_assert( sizeof( FCloudParams ) == 32ULL );

    static_assert( offsetof( FResolveParams, InternalExtentX ) == 0ULL );
    static_assert( offsetof( FResolveParams, RenderScale ) == 8ULL );
    static_assert( offsetof( FResolveParams, Exposure ) == 12ULL );
    static_assert( sizeof( FResolveParams ) == 16ULL );

    static_assert( offsetof( FPackedSurface, BaseColor ) == 0ULL );
    static_assert( offsetof( FPackedSurface, Metallic ) == 12ULL );
    static_assert( offsetof( FPackedSurface, Emission ) == 16ULL );
    static_assert( offsetof( FPackedSurface, EmissionStrength ) == 28ULL );
    static_assert( offsetof( FPackedSurface, Roughness ) == 32ULL );
    static_assert( offsetof( FPackedSurface, Transmission ) == 36ULL );
    static_assert( offsetof( FPackedSurface, Ior ) == 40ULL );
    static_assert( offsetof( FPackedSurface, Clearcoat ) == 44ULL );
    static_assert( sizeof( FPackedSurface ) == 48ULL );

} // namespace Lighting

} // namespace Lumen
