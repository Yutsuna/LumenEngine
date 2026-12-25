/**
 * @file Transmission.frag
 * @brief Share of the light behind a glass surface that it lets through, multiplied into what was drawn there.
 */

#version 460 core

#pragma lumen_program Transmission

#include <Lumen/Raster/Layout/FrameParams.glsl>

#include <Lumen/Raster/Surface/ShadingPoint.glsl>

#include <Lumen/Material/Lobes.glsl>

layout( location = 0 ) out vec4 OutColor;

void main ()
{
    const vec3 View        = normalize( Frame.Camera.Position - InWorldPosition );
    const FHitPoint Point  = RasterShadingPoint( View );
    const FSurface Surface = UnpackSurface( Frame.Surface );
    const float CosView    = Saturate( dot( Point.ShadingNormal, View ) );
    const float Through    = BsdfMakeLobes( Surface, CosView, 0.0 ).Glass *
                             ( 1.0 - FresnelDielectric( CosView, RasterRelativeIor( Point, Surface.Ior ) ) );

    OutColor = vec4( Surface.BaseColor * Through, 1.0 );
}
