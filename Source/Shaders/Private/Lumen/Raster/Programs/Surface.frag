/**
 * @file Surface.frag
 * @brief Linear radiance one surface sends: sun, sky ambient, sky reflection, emitters and emission, with the same
 *        surface model as the path tracer. Surfaces occlude the sun only: the sky light and its reflection reach
 *        everywhere. A glass surface adds this over what it lets through (Transmission.frag).
 * @details The sun disc is covered analytically: every glossy lobe is at least as wide as the disc, so a mirror shows a
 *          highlight of the radiance of the disc and the sky reflection leaves the disc out. Glass is smooth and no
 *          lobe of it takes a light sample: its reflection shows the disc itself.
 */

#version 460 core

#pragma lumen_program Surface

#include <Lumen/Geometry/Octahedral.glsl>
#include <Lumen/Raster/Layout/FrameParams.glsl>

#include <Lumen/Camera/Footprint.glsl>

#include <Lumen/Raster/Surface/ShadingPoint.glsl>

layout( binding = 0 ) uniform sampler2D CloudNoise;
layout( binding = 1 ) uniform sampler2D SkyIrradiance;
layout( binding = 2 ) uniform sampler2DArrayShadow ShadowMap;
layout( binding = 3 ) uniform sampler2D EmitterLights;
layout( binding = 4 ) uniform sampler2D CloudShadow;

#include <Lumen/Raster/Lighting/SunShadow.glsl>

#include <Lumen/Raster/AntiAliasing/Velocity.glsl>

#include <Lumen/Lighting/Sky.glsl>
#include <Lumen/Raster/Lighting/EmitterLights.glsl>

layout( location = 2 ) in vec4 InClipPosition;
layout( location = 3 ) in vec4 InPreviousClipPosition;

layout( location = 0 ) out vec4 OutColor;
layout( location = 1 ) out vec2 OutVelocity; /**< Kept with TAA only: where this point was in the previous image. */

/* */

/**
 * @brief Cosine-weighted average of the sky around InNormal (SkyIrradiance.frag).
 */
vec3 SkyAverageRadiance ( const vec3 InNormal )
{
    return textureLod( SkyIrradiance, OctahedralEncode( InNormal ) * 0.5 + 0.5, 0.0 ).rgb;
}

/* */

/**
 * @brief Share of the sun the clouds hide at InPosition, read where the ray toward the sun leaves the ground
 *        (CloudShadow.frag).
 */
float CloudShadowOpacity ( const vec3 InPosition )
{
    const vec2 Slope = Frame.Sun.Direction.xz / max( Frame.Sun.Direction.y, CloudsMinElevation );
    return textureLod( CloudShadow, ( InPosition.xz - Slope * InPosition.y ) / CloudsTileMetres, 0.0 ).r;
}

/* */

/**
 * @brief Sky seen in a lobe of roughness InAlpha around the mirror direction: sharp for a mirror, and tending to the
 *        average sky around a direction bent toward the normal as the lobe widens.
 */
vec3 SkyReflection ( const vec3 InNormal, const vec3 InView, const float InAlpha )
{
    const vec3 Mirrored  = reflect( -InView, InNormal );
    const vec3 Direction = SafeNormalize( mix( Mirrored, InNormal, InAlpha * InAlpha ), InNormal );
    const vec3 Sharp     = SkyRadiance( InWorldPosition, Direction, 2.0 * InAlpha, 0.0 );
    return mix( Sharp, SkyAverageRadiance( Direction ), InAlpha );
}

/* */

void main ()
{
    const FSurface Surface = UnpackSurface( Frame.Surface );
    const vec3 View        = RasterViewDirection();
    const FHitPoint Point  = RasterShadingPoint( View );
    const vec3 Normal      = Point.ShadingNormal;
    const float CosView    = Saturate( dot( Normal, View ) );

    const float SunAlpha     = 0.5 * acos( clamp( Frame.Sun.CosAngularRadius, -1.0, 1.0 ) );
    const FBsdfLobes Lobes   = BsdfMakeLobes( Surface, CosView, SunAlpha );
    const float SunShadowing = SunVisibility( InWorldPosition, Point.GeometricNormal );

    float UnusedPdf;
    const vec3 Sun = BsdfEvaluate( Point, Surface, Lobes, View, Frame.Sun.Direction, UnusedPdf ) * Frame.Sun.Irradiance *
                     ( 1.0 - CloudShadowOpacity( InWorldPosition ) ) * SunShadowing;

    const vec3 Diffuse = Surface.BaseColor * Lobes.Diffuse * SkyAverageRadiance( Normal );

    const float BaseAlpha = GgxAlphaFromRoughness( Surface.Roughness );
    const vec3 Weight     = FresnelSchlick( CosView, Surface.BaseColor ) * Lobes.Metal + vec3( Lobes.Specular );
    vec3 Reflection       = Weight * SkyReflection( Normal, View, BaseAlpha );
    if ( Lobes.Coat > 0.0 )
    {
        Reflection += Lobes.Coat * SkyReflection( Normal, View, GgxAlphaFromRoughness( BsdfCoatRoughness ) );
    }
    if ( Lobes.Glass > 0.0 )
    {
        Reflection += Lobes.Glass * FresnelDielectric( CosView, InterfaceIor( Point.bFrontFace, Surface.Ior ) ) *
                      SkyRadiance( InWorldPosition, reflect( -View, Normal ), PixelFootprint(), SunShadowing );
    }

    const vec3 Emitted  = EmitterLighting( Point, Surface, CosView, View ) + Surface.EmittedRadiance;
    const vec3 Radiance = Sun + Diffuse + Reflection + Emitted;
    OutColor            = StoredRadiance( Radiance );
    OutVelocity         = ScreenVelocity( InClipPosition, InPreviousClipPosition );
}
