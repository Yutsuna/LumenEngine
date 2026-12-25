/**
 * @file Surface.frag
 * @brief Linear radiance of one opaque surface: sun, sky ambient, sky reflection and emission, with the same surface model
 *        as the path tracer. Surfaces occlude the sun only: the sky light and its reflection reach everywhere.
 * @details The sun disc is covered analytically: every glossy lobe is at least as wide as the disc, so a mirror shows a
 *          highlight of the radiance of the disc and the sky reflection leaves the disc out.
 */

#version 460 core

#pragma lumen_program Surface

#include <Lumen/Geometry/Octahedral.glsl>
#include <Lumen/Raster/Layout/FrameParams.glsl>

layout( binding = 0 ) uniform sampler2D CloudNoise;
layout( binding = 1 ) uniform sampler2D SkyIrradiance;
layout( binding = 2 ) uniform sampler2DArrayShadow ShadowMap;

#include <Lumen/Raster/Lighting/SunShadow.glsl>

#include <Lumen/Raster/AntiAliasing/Velocity.glsl>

#include <Lumen/Lighting/Sky.glsl>
#include <Lumen/Material/Bsdf.glsl>

layout( location = 0 ) in vec3 InWorldPosition;
layout( location = 1 ) in vec3 InWorldNormal;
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
    const vec3 View        = normalize( Frame.Camera.Position - InWorldPosition );

    vec3 GeometricNormal = SafeNormalize( cross( dFdx( InWorldPosition ), dFdy( InWorldPosition ) ), View );
    GeometricNormal      = dot( GeometricNormal, View ) < 0.0 ? -GeometricNormal : GeometricNormal;
    vec3 Normal          = SafeNormalize( InWorldNormal, GeometricNormal );
    Normal               = dot( Normal, GeometricNormal ) < 0.0 ? -Normal : Normal;
    Normal               = dot( Normal, View ) <= 0.0 ? GeometricNormal : Normal;

    const FHitPoint Point = FHitPoint( InWorldPosition, GeometricNormal, Normal, 0u, gl_FrontFacing );
    const float CosView   = Saturate( dot( Normal, View ) );

    const float SunAlpha   = 0.5 * acos( clamp( Frame.Sun.CosAngularRadius, -1.0, 1.0 ) );
    const FBsdfLobes Lobes = BsdfMakeLobes( Surface, CosView, SunAlpha );

    float UnusedPdf;
    const vec3 Sun = BsdfEvaluate( Point, Surface, Lobes, View, Frame.Sun.Direction, UnusedPdf ) * Frame.Sun.Irradiance *
                     ( 1.0 - CloudsOpacity( InWorldPosition, Frame.Sun.Direction, 0.0 ) ) *
                     SunVisibility( InWorldPosition, GeometricNormal );

    const vec3 Diffuse = Surface.BaseColor * Lobes.Diffuse * SkyAverageRadiance( Normal );

    const float BaseAlpha = GgxAlphaFromRoughness( Surface.Roughness );
    const vec3 Weight     = FresnelSchlick( CosView, Surface.BaseColor ) * Lobes.Metal +
                            vec3( Lobes.Specular + Lobes.Glass * FresnelDielectric( CosView, Surface.Ior ) );
    vec3 Reflection       = Weight * SkyReflection( Normal, View, BaseAlpha );
    if ( Lobes.Coat > 0.0 )
    {
        Reflection += Lobes.Coat * SkyReflection( Normal, View, GgxAlphaFromRoughness( BsdfCoatRoughness ) );
    }

    const vec3 Radiance = Sun + Diffuse + Reflection + Surface.EmittedRadiance;
    OutColor            = vec4( min( Radiance, vec3( RasterMaxRadiance ) ), 1.0 );
    OutVelocity         = ScreenVelocity( InClipPosition, InPreviousClipPosition );
}
