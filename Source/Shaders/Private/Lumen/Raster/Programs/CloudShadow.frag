/**
 * @file CloudShadow.frag
 * @brief Bakes the shadow of the clouds on the ground: the share of the solar disc they hide at each place of one period of
 *        the layer.
 * @details Blended over what the target holds with the weight of the new shadow. While the light changes, a cloud then
 *          crosses the ground progressively, where the exact shadow would blink. The colour is multiplied by its weight.
 */

#version 460 core

#pragma lumen_program CloudShadow

#include <Lumen/Raster/Layout/FrameParams.glsl>

layout( binding = 0 ) uniform sampler2D CloudNoise;

#include <Lumen/Lighting/Clouds.glsl>

layout( location = 0 ) out vec4 OutOpacity;

void main ()
{
    const vec2 Ground   = gl_FragCoord.xy / Frame.Resolve.InternalExtent * CloudsTileMetres;
    const float SunSide = sqrt( Frame.Sun.SolidAngle ); /**< Of the square as large as the disc, at a distance of one. */
    const float Opacity = CloudsOpacity( vec3( Ground.x, 0.0, Ground.y ), Frame.Sun.Direction, SunSide );
    OutOpacity          = vec4( vec3( Opacity ), 1.0 ) * Frame.Clouds.ShadowWeight;
}
