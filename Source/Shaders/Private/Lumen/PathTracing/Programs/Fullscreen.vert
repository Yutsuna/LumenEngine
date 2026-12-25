/**
 * @file Fullscreen.vert
 * @brief Fullscreen triangle the image is presented with.
 */

#version 460 core

#include <Lumen/Geometry/FullscreenTriangle.glsl>

void main ()
{
    gl_Position = FullscreenTrianglePosition( gl_VertexID );
}
