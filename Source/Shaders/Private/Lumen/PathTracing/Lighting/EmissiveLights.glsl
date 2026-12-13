/**
 * @file EmissiveLights.glsl
 * @brief Emissive triangles sampled as area lights, in proportion to the power they emit.
 */

#ifndef LUMEN_PT_LIGHTING_EMISSIVE_LIGHTS_GLSL
#define LUMEN_PT_LIGHTING_EMISSIVE_LIGHTS_GLSL

#include <Lumen/Color/Luminance.glsl>
#include <Lumen/Core/Constants.glsl>
#include <Lumen/Core/Math.glsl>
#include <Lumen/Random/Pcg.glsl>

#include <Lumen/PathTracing/Lighting/LightSample.glsl>
#include <Lumen/PathTracing/Scene/Surface.glsl>

/**
 * @brief Index of the first emitter whose cumulative probability exceeds InRandom (binary search).
 */
uint FindEmitter ( const float InRandom )
{
    uint Low  = 0u;
    uint High = Frame.Integrator.EmissiveCount - 1u;
    while ( Low < High )
    {
        const uint Middle = ( Low + High ) / 2u;
        if ( LoadEmissive( Middle ).Cdf > InRandom )
        {
            High = Middle;
        }
        else
        {
            Low = Middle + 1u;
        }
    }
    return Low;
}

/* */

/**
 * @brief Density, per unit of solid angle, with which SampleEmissiveLight reaches a point of an emitter.
 * @details A triangle is picked with probability Area * Luminance / EmissivePower and a point uniformly on
 *          it, so the density per unit of area is Luminance / EmissivePower whatever the triangle; it only
 *          needs the emitted radiance at the point, which every hit already knows.
 * @param InEmittedRadiance Radiance the surface emits.
 * @param InDistance Distance from the shading point to the emitter point.
 * @param InCosLight Cosine between the emitter normal and the direction back to the shading point.
 */
float EmissiveLightPdf ( const vec3 InEmittedRadiance, const float InDistance, const float InCosLight )
{
    if ( Frame.Integrator.EmissiveCount == 0u || Frame.Integrator.EmissivePower <= 0.0 || InCosLight <= 0.0 )
    {
        return 0.0;
    }
    const float AreaPdf = Luminance( InEmittedRadiance ) / Frame.Integrator.EmissivePower;
    return AreaPdf * Square( InDistance ) / InCosLight;
}

/* */

/**
 * @brief Picks one emissive triangle in proportion to its power, then a point uniformly on it.
 * @details Emitters are one-sided: a sample seen from behind is rejected.
 */
bool SampleEmissiveLight ( const vec3 InPoint, inout FRng InOutRng, out FLightSample OutSample )
{
    OutSample = MakeEmptyLightSample();

    if ( Frame.Integrator.EmissiveCount == 0u || Frame.Integrator.EmissivePower <= 0.0 )
    {
        return false;
    }

    const FPackedEmissive Emitter  = LoadEmissive( FindEmitter( RngNextFloat( InOutRng ) ) );
    const FPackedTriangle Triangle = LoadTriangle( Emitter.TriangleIndex );

    const vec2 Random      = RngNextFloat2( InOutRng );
    const float RootRandom = sqrt( Random.x );
    const vec3 LightPoint  = Triangle.Vertex0 * ( 1.0 - RootRandom ) + Triangle.Vertex1 * ( RootRandom * ( 1.0 - Random.y ) ) +
                             Triangle.Vertex2 * ( RootRandom * Random.y );

    const vec3 ToLight          = LightPoint - InPoint;
    const float DistanceSquared = dot( ToLight, ToLight );
    if ( DistanceSquared <= LUMEN_NEARLY_ZERO )
    {
        return false;
    }

    const float Distance = sqrt( DistanceSquared );
    const vec3 Direction = ToLight / Distance;
    const vec3 LightNormal =
        SafeNormalize( cross( Triangle.Vertex1 - Triangle.Vertex0, Triangle.Vertex2 - Triangle.Vertex0 ), -Direction );
    const float CosLight = dot( LightNormal, -Direction );
    if ( CosLight <= 0.0 || Emitter.Probability <= 0.0 )
    {
        return false;
    }

    OutSample.Direction = Direction;
    OutSample.Distance  = Distance;
    OutSample.Radiance  = LoadSurface( Triangle.SurfaceIndex ).EmittedRadiance;
    OutSample.Pdf       = ( Emitter.Probability / max( Emitter.Area, LUMEN_MIN_DIVISOR ) ) * DistanceSquared / CosLight;
    return true;
}

#endif // LUMEN_PT_LIGHTING_EMISSIVE_LIGHTS_GLSL
