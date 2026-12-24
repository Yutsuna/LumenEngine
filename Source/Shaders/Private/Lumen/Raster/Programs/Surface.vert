/**
 * @file Surface.vert
 * @brief Places one opaque surface draw in the world and on the screen.
 */

#version 460 core

#pragma lumen_program Surface

#include <Lumen/Raster/Layout/FrameParams.glsl>

layout( location = 0 ) in vec3 InPosition;
layout( location = 2 ) in vec3 InNormal;

layout( location = 0 ) out vec3 OutWorldPosition;
layout( location = 1 ) out vec3 OutWorldNormal;

void main ()
{
    const vec4 WorldPosition = Frame.World * vec4( InPosition, 1.0 );

    OutWorldPosition = WorldPosition.xyz;
    OutWorldNormal   = transpose( inverse( mat3( Frame.World ) ) ) * InNormal;
    gl_Position      = Frame.ViewProjection * WorldPosition;
}
