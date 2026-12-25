/**
 * @file Fullscreen.vert
 * @brief Fullscreen vertex stage of the raster programs that shade every pixel: one program directive for each.
 * @details The triangle lies on the far plane (depth 0 of the reversed convention), which the sky test relies on.
 */

#version 460 core

#pragma lumen_program CloudNoise
#pragma lumen_program SkyIrradiance
#pragma lumen_program Sky
#pragma lumen_program Display
#pragma lumen_program ResolveSamples
#pragma lumen_program Taa
#pragma lumen_program Fxaa
#pragma lumen_program EmitterLights
#pragma lumen_program CloudShadow

#include <Lumen/Geometry/FullscreenTriangle.glsl>

void main ()
{
    gl_Position = FullscreenTrianglePosition( gl_VertexID );
}
