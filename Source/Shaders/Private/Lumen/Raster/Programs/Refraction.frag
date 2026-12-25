/**
 * @file Refraction.frag
 * @brief The sky seen through a glass surface, bent by it. Drawn on the far plane, where the depth test keeps the pixels
 *        no opaque surface covered: what lies behind the glass elsewhere is not deflected.
 * @details The ray is bent once, at the surface drawn.
 */

#version 460 core

#pragma lumen_program Refraction

#include <Lumen/Raster/Layout/FrameParams.glsl>

#include <Lumen/Camera/Footprint.glsl>

#include <Lumen/Raster/Surface/ShadingPoint.glsl>

layout( binding = 0 ) uniform sampler2D CloudNoise;

#include <Lumen/Lighting/Sky.glsl>

layout( location = 0 ) out vec4 OutColor;

void main ()
{
    const vec3 View       = normalize( Frame.Camera.Position - InWorldPosition );
    const FHitPoint Point = RasterShadingPoint( View );
    const float Ior       = UnpackSurface( Frame.Surface ).Ior;

    /**
     * INFO: A ray that cannot leave the glass keeps its way.
     */
    const vec3 Bent      = refract( -View, Point.ShadingNormal, 1.0 / RasterRelativeIor( Point, Ior ) );
    const vec3 Direction = SafeNormalize( Bent, -View );

    OutColor = vec4( min( SkyRadiance( InWorldPosition, Direction, PixelFootprint(), 1.0 ), vec3( RasterMaxRadiance ) ), 1.0 );
    gl_FragDepth = 0.0;
}
