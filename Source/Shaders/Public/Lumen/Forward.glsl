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
#define LUMEN_ATTRIB_COLOR 1

/**
 * @layout(std140, binding = 0) uniform LumenForward
 * @brief Uniform buffer for forward pass frame constants.
 *
 * @var View The view matrix.
 * @var Projection The projection matrix, whose depth is 1 on the near plane and 0 on the far plane.
 * @var World The world matrix.
 */
layout( std140, binding = 0 ) uniform LumenForward
{
    mat4 View;       /**< Offset = 0 */
    mat4 Projection; /**< Offset = 64 */
    mat4 World;      /**< Offset = 128 */
}
Frame; /**< 192 bytes in std140 */

#endif // LUMEN_FORWARD_GLSL
