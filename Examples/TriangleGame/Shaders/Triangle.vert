/**
 * @file Triangle.vert
 * @brief Vertex shader for the triangle game.
 */

#version 460 core

#include <Lumen/Forward.glsl>

layout( location = LUMEN_ATTRIB_POSITION ) in vec3 InPosition;
layout( location = LUMEN_ATTRIB_COLOR ) in vec3 InColor;
layout( location = 0 ) out vec3 Color;

void main ()
{
    gl_Position = Frame.Projection * Frame.View * Frame.World * vec4( InPosition, 1.0 );
    Color       = InColor;
}
