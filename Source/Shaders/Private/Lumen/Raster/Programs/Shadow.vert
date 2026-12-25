/**
 * @file Shadow.vert
 * @brief Places one draw in the shadow map of a cascade: Frame.ViewProjection is the matrix of that cascade.
 */

#version 460 core

#pragma lumen_program Shadow

#include <Lumen/Raster/Layout/FrameParams.glsl>

layout( location = 0 ) in vec3 InPosition;

void main ()
{
    gl_Position = Frame.ViewProjection * ( Frame.World * vec4( InPosition, 1.0 ) );
}
