/**
 * @file PathIntegrator.glsl
 * @brief Unidirectional path tracer: one radiance sample per call.
 */

#ifndef LUMEN_PT_INTEGRATOR_PATH_INTEGRATOR_GLSL
#define LUMEN_PT_INTEGRATOR_PATH_INTEGRATOR_GLSL

#include <Lumen/Core/Math.glsl>
#include <Lumen/Geometry/Ray.glsl>
#include <Lumen/Random/Pcg.glsl>

#include <Lumen/PathTracing/Integrator/DirectLighting.glsl>
#include <Lumen/PathTracing/Lighting/Sky.glsl>
#include <Lumen/PathTracing/Material/Bsdf.glsl>
#include <Lumen/PathTracing/Scene/Bvh.glsl>
#include <Lumen/PathTracing/Scene/Hit.glsl>
#include <Lumen/PathTracing/Scene/Surface.glsl>

/**
 * Survival never exceeds one: a lossless path (mirror, clear glass) is never killed, MaxBounces alone bounds it.
 */
const float RussianRouletteMinSurvival = 0.05;
const float RussianRouletteMaxSurvival = 1.0;

/**
 * @brief Replaces a non-finite sample by black and caps the others: one NaN or one firefly must not be able
 *        to poison the running average of a pixel for good.
 */
vec3 SanitizeRadiance ( const vec3 InRadiance )
{
    if ( !IsFinite( InRadiance ) )
    {
        return vec3( 0.0 );
    }
    return clamp( InRadiance, vec3( 0.0 ), vec3( Frame.Integrator.MaxRadiance ) );
}

/* */

/**
 * @brief Radiance carried back along InPrimaryRay by one random path.
 * @details Light is gathered in two exclusive ways. Diffuse vertices call next-event estimation, so a path that
 *          leaves a diffuse vertex must not count emission nor the sun disc on its next hit. Every other lobe is
 *          reached only by the sampled path, which therefore counts them: bSpecularPath tracks which case applies,
 *          and starts true because a camera ray is a specular continuation.
 *          MaxBounces bounds the number of surface interactions evaluated, the primary hit included. The ray leaving
 *          the last of them is still traced, so the sky or the emitter it reaches is counted; it scatters no further.
 */
vec3 PathTraceRadiance ( const FRay InPrimaryRay, inout FRng InOutRng )
{
    vec3 Radiance      = vec3( 0.0 );
    vec3 Throughput    = vec3( 1.0 );
    bool bSpecularPath = true;
    FRay Ray           = InPrimaryRay;

    const uint BounceLimit = min( Frame.Integrator.MaxBounces, LUMEN_PT_MAX_BOUNCES_LIMIT );
    for ( uint Bounce = 0u; Bounce <= BounceLimit; Bounce++ )
    {
        FHit Hit;
        if ( !BvhTraceClosest( Ray, Hit ) )
        {
            Radiance += Throughput * SkyRadiance( Ray.Origin, Ray.Direction, bSpecularPath );
            break;
        }

        const FHitPoint Point  = ResolveHitPoint( Ray, Hit );
        const FSurface Surface = LoadSurface( Point.SurfaceIndex );

        if ( bSpecularPath && Point.bFrontFace )
        {
            Radiance += Throughput * Surface.EmittedRadiance;
        }
        if ( Bounce == BounceLimit )
        {
            break;
        }

        Radiance += Throughput * EstimateDirectLighting( Point, Surface, -Ray.Direction, InOutRng );

        const FBsdfSample Bsdf = BsdfSample( Point, Surface, Ray.Direction, InOutRng );
        if ( !Bsdf.bValid )
        {
            break;
        }

        Throughput *= Bsdf.Weight;
        bSpecularPath = Bsdf.bSpecular;
        Ray =
            MakeRay( OffsetRayOrigin( Point, Bsdf.Direction ), Bsdf.Direction, Frame.Integrator.RayEpsilon, LUMEN_FAR_DISTANCE );

        if ( Bounce >= Frame.Integrator.RussianRouletteDepth )
        {
            const float Survival = clamp( MaxComponent( Throughput ), RussianRouletteMinSurvival, RussianRouletteMaxSurvival );
            if ( RngNextFloat( InOutRng ) > Survival )
            {
                break;
            }
            Throughput /= Survival;
        }
    }

    return SanitizeRadiance( Radiance );
}

#endif // LUMEN_PT_INTEGRATOR_PATH_INTEGRATOR_GLSL
