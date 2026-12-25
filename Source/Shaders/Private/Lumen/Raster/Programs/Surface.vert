/**
 * @file Surface.vert
 * @brief Places one surface draw in the world and on the screen.
 */

#version 460 core

#pragma lumen_program Surface
#pragma lumen_program Refraction
#pragma lumen_program Transmission

#include <Lumen/Raster/Layout/FrameParams.glsl>

layout( location = 0 ) in vec3 InPosition;
layout( location = 2 ) in vec3 InNormal;

layout( location = 0 ) out vec3 OutWorldPosition;
layout( location = 1 ) out vec3 OutWorldNormal;
layout( location = 2 ) out vec4 OutClipPosition;
layout( location = 3 ) out vec4 OutPreviousClipPosition;

void main ()
{
    const vec4 WorldPosition = Frame.World * vec4( InPosition, 1.0 );

    OutWorldPosition = WorldPosition.xyz;
    OutWorldNormal   = transpose( inverse( mat3( Frame.World ) ) ) * InNormal;
    gl_Position      = Frame.ViewProjection * WorldPosition;

    OutClipPosition         = gl_Position;
    OutPreviousClipPosition = Frame.PreviousClipFromObject * vec4( InPosition, 1.0 );
}
