/**
 * @file CloudNoise.frag
 * @brief Bakes one period of the cloud noise into a texture, once per raster pass.
 */

#version 460 core

#pragma lumen_program CloudNoise

#include <Lumen/Lighting/CloudNoise.glsl>
#include <Lumen/Raster/Layout/FrameParams.glsl>

layout( location = 0 ) out float OutRank;

void main ()
{
    OutRank = EvaluateCloudRankInPeriod( gl_FragCoord.xy / Frame.Resolve.InternalExtent );
}
