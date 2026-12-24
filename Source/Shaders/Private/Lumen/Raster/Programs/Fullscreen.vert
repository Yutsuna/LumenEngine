/**
 * @file Fullscreen.vert
 * @brief Fullscreen vertex stage of the raster programs that shade every pixel: one program directive for each.
 */

#version 460 core

#pragma lumen_program Display

#include <Lumen/Geometry/FullscreenTriangle.glsl>

void main ()
{
    gl_Position = FullscreenTrianglePosition( gl_VertexID );
}
