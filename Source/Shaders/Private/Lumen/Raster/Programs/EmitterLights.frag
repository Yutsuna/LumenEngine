/**
 * @file EmitterLights.frag
 * @brief Writes the lights of the frame into the texture the surfaces read (Lighting/EmitterLights.glsl).
 * @details Its block takes the place of the frame block, of the same name and size. The CPU mirror is
 *          FEmitterLightParams (Renderer/Raster/RasterFrameParams.hpp).
 */

#version 460 core

#pragma lumen_program EmitterLights

layout( std140, binding = 0 ) uniform LumenRasterFrame
{
    vec4 PositionRadius[16]; /**< As many as MaxEmitterLights on the CPU, written as a number for the reflection. */
    vec4 Radiance[16];
}
Frame;

layout( location = 0 ) out vec4 OutColor;

void main ()
{
    const int Light = int( gl_FragCoord.x );
    OutColor        = gl_FragCoord.y < 1.0 ? Frame.PositionRadius[Light] : Frame.Radiance[Light];
}
