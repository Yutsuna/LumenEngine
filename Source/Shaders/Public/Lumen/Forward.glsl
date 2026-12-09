/**
 * @file Forward.glsl
 * @brief Forward pass contract: vertex attributes and frame constants.
 */

#ifndef LUMEN_FORWARD_GLSL
#define LUMEN_FORWARD_GLSL

/**
 * Vertex attributes. Fixed locations of the forward pipeline.
 */

#define LUMEN_ATTRIB_POSITION 0
#define LUMEN_ATTRIB_COLOR    1

/**
 * Frame constants. View and Projection once per pass, World per draw.
 * Byte offsets: View 0, Projection 64, World 128. Total 192 bytes in std140.
 */

layout( std140, binding = 0 ) uniform UniformBlock0
{
    mat4 View;
    mat4 Projection;
    mat4 World;
} Frame;

#endif // LUMEN_FORWARD_GLSL
