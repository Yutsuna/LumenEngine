/**
 * @file EmitterLights.glsl
 * @brief Light the emissive surfaces of the frame send to a surface, each taken as a sphere light and without shadows.
 * @details The lights are the columns of EmitterLights, written by the EmitterLights program: the centre and radius in
 *          the first row, the emitted radiance in the second; a radius of zero ends the list. The program that includes
 *          this file declares `uniform sampler2D EmitterLights`.
 */

#ifndef LUMEN_RASTER_EMITTER_LIGHTS_GLSL
#define LUMEN_RASTER_EMITTER_LIGHTS_GLSL

#include <Lumen/Material/Bsdf.glsl>

/**
 * @brief Radiance InPoint reflects toward InView from every emitter.
 * @details A sphere of radius R at distance d covers, seen face on, the projected solid angle pi R^2 / d^2. Its light is
 *          taken from the direction of its centre, with glossy lobes at least as wide as the sphere. A flat or convex
 *          emitter does not light itself, the centre of its sphere lying behind it or in its plane; a hollow one does.
 */
vec3 EmitterLighting ( const FHitPoint InPoint, const FSurface InSurface, const float InCosView, const vec3 InView )
{
    vec3 Radiance = vec3( 0.0 );
    for ( int Light = 0; Light < textureSize( EmitterLights, 0 ).x; ++Light )
    {
        const vec4 Sphere = texelFetch( EmitterLights, ivec2( Light, 0 ), 0 );
        if ( Sphere.w <= 0.0 )
        {
            break;
        }
        const vec3 ToLight     = Sphere.xyz - InPoint.Position;
        const float Distance2  = max( dot( ToLight, ToLight ), Square( Sphere.w ) );
        const float SinSquare  = Square( Sphere.w ) / Distance2;
        const vec3 Direction   = SafeNormalize( ToLight, -InPoint.ShadingNormal );
        const float Alpha      = 0.5 * asin( sqrt( SinSquare ) );
        const FBsdfLobes Lobes = BsdfMakeLobes( InSurface, InCosView, Alpha );

        float UnusedPdf;
        Radiance += BsdfEvaluate( InPoint, InSurface, Lobes, InView, Direction, UnusedPdf ) *
                    texelFetch( EmitterLights, ivec2( Light, 1 ), 0 ).rgb * ( LUMEN_PI * SinSquare );
    }
    return Radiance;
}

#endif // LUMEN_RASTER_EMITTER_LIGHTS_GLSL
