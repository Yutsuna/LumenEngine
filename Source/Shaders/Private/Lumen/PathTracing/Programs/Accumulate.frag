/**
 * @file Accumulate.frag
 * @brief Traces one path per pixel and folds it into the running average of the history texture.
 */

#version 460 core

#include <Lumen/PathTracing/Integrator/Camera.glsl>
#include <Lumen/PathTracing/Integrator/PathIntegrator.glsl>
#include <Lumen/PathTracing/Layout/FrameParams.glsl>

#include <Lumen/Random/Pcg.glsl>

layout( binding = LUMEN_PT_BINDING_HISTORY_TEXTURE ) uniform sampler2D History;

layout( location = 0 ) out vec4 OutAccumulated;

void main ()
{
    const ivec2 Pixel = ivec2( gl_FragCoord.xy );

    FRng Rng = RngCreate( uvec3( Pixel, Frame.Integrator.SampleIndex ) );

    const vec2 Jitter = RngNextFloat2( Rng );
    const FRay Ray    = GeneratePrimaryRay( vec2( Pixel ) + Jitter );
    const vec3 Sample = PathTraceRadiance( Ray, Rng );

    vec3 Accumulated = Sample;
    if ( Frame.Integrator.HistoryCount > 0u )
    {
        /**
         * INFO: Incremental mean: stays accurate over thousands of samples
         *       unlike ( sum + x ) / ( n + 1 ).
         */
        const vec3 Previous = texelFetch( History, Pixel, 0 ).rgb;
        Accumulated         = mix( Previous, Sample, 1.0 / float( Frame.Integrator.HistoryCount + 1u ) );
    }

    OutAccumulated = vec4( Accumulated, 1.0 );
}
