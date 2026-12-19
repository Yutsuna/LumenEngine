/**
 * @file Overlay.vert
 * @brief Overlay vertex stage: pixel positions to clip space, UV and premultiplied color passed through.
 */

#version 460 core

#include <Lumen/Overlay/Layout/Frame.glsl>

layout( location = LUMEN_OVERLAY_ATTRIB_POSITION ) in vec2 InPosition;
layout( location = LUMEN_OVERLAY_ATTRIB_UV ) in vec2 InUV;
layout( location = LUMEN_OVERLAY_ATTRIB_COLOR ) in vec4 InColor;

layout( location = 0 ) out vec2 UV;
layout( location = 1 ) out vec4 Color;

void main ()
{
    gl_Position = vec4( InPosition * Frame.Scale + Frame.Offset, 0.0, 1.0 );
    UV          = InUV;
    Color       = InColor;
}
