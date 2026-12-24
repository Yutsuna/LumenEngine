/**
 * @file SkyIrradiance.frag
 * @brief Bakes, for every normal of an octahedral map, the cosine-weighted average of the sky radiance. Redone only when
 *        the environment changes.
 * @details A surface of albedo A lit by the sky alone shows A times the value of its normal. The sun disc is left out: the
 *          surfaces light themselves from it analytically.
 */

#version 460 core

#pragma lumen_program SkyIrradiance

#include <Lumen/Geometry/Octahedral.glsl>
#include <Lumen/Raster/Layout/FrameParams.glsl>
#include <Lumen/Sampling/Hemisphere.glsl>

layout( binding = 0 ) uniform sampler2D CloudNoise;

#include <Lumen/Lighting/Sky.glsl>

/** Directions averaged for each normal. */
const int SkyIrradianceSamples = 128;
/** Fraction of a turn between two successive directions: the golden ratio spreads them evenly. */
const float SkyIrradianceTurn = 0.618034;

layout( location = 0 ) out vec4 OutRadiance;

void main ()
{
    const vec3 Normal = OctahedralDecode( gl_FragCoord.xy / Frame.Resolve.InternalExtent * 2.0 - 1.0 );

    vec3 Radiance = vec3( 0.0 );
    for ( int Sample = 0; Sample < SkyIrradianceSamples; Sample++ )
    {
        const float Order = float( Sample ) + 0.5;
        const vec2 Point  = vec2( Order / float( SkyIrradianceSamples ), fract( Order * SkyIrradianceTurn ) );
        Radiance += SkyRadiance( vec3( 0.0 ), CosineHemisphereDirection( Normal, Point ), 0.0, 0.0 );
    }
    OutRadiance = vec4( min( Radiance / float( SkyIrradianceSamples ), vec3( RasterMaxRadiance ) ), 1.0 );
}
