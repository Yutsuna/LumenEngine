/**
 * @file Overlay.frag
 * @brief Overlay pixel stage: premultiplied vertex color scaled by the atlas coverage.
 */

#version 460 core

#include <Lumen/Overlay/Layout/Frame.glsl>

layout( binding = LUMEN_OVERLAY_BINDING_ATLAS ) uniform sampler2D Atlas;

layout( location = 0 ) in vec2 UV;
layout( location = 1 ) in vec4 Color;

layout( location = 0 ) out vec4 OutColor;

void main ()
{
    OutColor = Color * texture( Atlas, UV ).r;
}
