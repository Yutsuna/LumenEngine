/**
 * @file Frame.glsl
 * @brief Overlay contract: vertex attributes, frame constants and the atlas binding.
 */

#ifndef LUMEN_OVERLAY_LAYOUT_FRAME_GLSL
#define LUMEN_OVERLAY_LAYOUT_FRAME_GLSL

/** Vertex attribute locations of the overlay pipeline. */
#define LUMEN_OVERLAY_ATTRIB_POSITION 0
#define LUMEN_OVERLAY_ATTRIB_UV 1
#define LUMEN_OVERLAY_ATTRIB_COLOR 2

/** Texture unit of the single-channel atlas. */
#define LUMEN_OVERLAY_BINDING_ATLAS 0

/**
 * @layout(std140, binding = 0) uniform LumenOverlay
 * @brief Maps overlay pixels (origin top-left, y down) to clip space.
 *
 * @var Scale Clip units per pixel: ( 2 / width, -2 / height ).
 * @var Offset Clip position of pixel (0, 0): ( -1, 1 ).
 */
layout( std140, binding = 0 ) uniform LumenOverlay
{
    vec2 Scale;  /**< Offset = 0 */
    vec2 Offset; /**< Offset = 8 */
}
Frame; /**< 16 bytes in std140 */

#endif // LUMEN_OVERLAY_LAYOUT_FRAME_GLSL
