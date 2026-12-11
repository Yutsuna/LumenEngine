/**
 * @file EmissiveLights.glsl
 * @brief Emissive triangles sampled as area lights.
 */

#ifndef LUMEN_PT_LIGHTING_EMISSIVE_LIGHTS_GLSL
#define LUMEN_PT_LIGHTING_EMISSIVE_LIGHTS_GLSL

#include <Lumen/Core/Constants.glsl>
#include <Lumen/Core/Math.glsl>
#include <Lumen/Random/Pcg.glsl>
#include <Lumen/PathTracing/Layout/FrameParams.glsl>
#include <Lumen/PathTracing/Layout/SceneBuffers.glsl>
#include <Lumen/PathTracing/Lighting/LightSample.glsl>
#include <Lumen/PathTracing/Scene/Surface.glsl>

/**
 * @brief Picks one emissive triangle uniformly, then a point uniformly on it.
 * @details pdf = ( 1 / EmissiveCount ) * ( 1 / Area ) per unit of area, converted to solid angle with
 *          Distance^2 / cos( theta light ). Emitters are one-sided: a sample seen from behind is rejected.
 *          Choosing the emitter by power instead of uniformly would cut the variance of scenes with
 *          unequal emitters; the pdf is explicit, so that change stays local to this function.
 */
bool SampleEmissiveLight ( const vec3 InPoint, inout FRng InOutRng, out FLightSample OutSample )
{
    OutSample = MakeEmptyLightSample();

    const uint EmitterCount = Frame.Scene.EmissiveCount;
    if ( EmitterCount == 0u )
    {
        return false;
    }

    const uint EmitterIndex = min( uint( RngNextFloat( InOutRng ) * float( EmitterCount ) ), EmitterCount - 1u );
    const FPackedEmissive Emitter  = LoadEmissive( EmitterIndex );
    const FPackedTriangle Triangle = LoadTriangle( Emitter.TriangleIndex );

    const vec2 Random      = RngNextFloat2( InOutRng );
    const float RootRandom = sqrt( Random.x );
    const vec3 LightPoint  = Triangle.Vertex0 * ( 1.0 - RootRandom )
                           + Triangle.Vertex1 * ( RootRandom * ( 1.0 - Random.y ) )
                           + Triangle.Vertex2 * ( RootRandom * Random.y );

    const vec3 ToLight = LightPoint - InPoint;
    const float DistanceSquared = dot( ToLight, ToLight );
    if ( DistanceSquared <= LUMEN_NEARLY_ZERO )
    {
        return false;
    }

    const float Distance  = sqrt( DistanceSquared );
    const vec3 Direction  = ToLight / Distance;
    const vec3 LightNormal = SafeNormalize( cross( Triangle.Vertex1 - Triangle.Vertex0, Triangle.Vertex2 - Triangle.Vertex0 ),
                                            -Direction );
    const float CosLight  = dot( LightNormal, -Direction );
    if ( CosLight <= 0.0 )
    {
        return false;
    }

    OutSample.Direction  = Direction;
    OutSample.Distance   = Distance;
    OutSample.Radiance   = LoadSurface( Triangle.SurfaceIndex ).EmittedRadiance;
    OutSample.InversePdf = float( EmitterCount ) * Emitter.Area * CosLight / DistanceSquared;
    return true;
}

#endif // LUMEN_PT_LIGHTING_EMISSIVE_LIGHTS_GLSL
