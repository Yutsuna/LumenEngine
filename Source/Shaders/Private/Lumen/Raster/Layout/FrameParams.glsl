/**
 * @file FrameParams.glsl
 * @brief The constant block every raster program declares. The CPU mirror is Renderer/Raster/RasterFrameParams.hpp.
 * @details The members up to AntiAliasing are written once per program and frame; the following ones once per draw.
 *          The block fills the 512 bytes of inline constants a device is asked for.
 */

#ifndef LUMEN_RASTER_FRAME_PARAMS_GLSL
#define LUMEN_RASTER_FRAME_PARAMS_GLSL

#include <Lumen/Lighting/FrameBlocks.glsl>
#include <Lumen/Material/Surface.glsl>

/**
 * @struct FShadowParams
 * @brief Where the cascades of the sun shadow lie, in the space of the light; the sun direction completes its basis.
 */
struct FShadowParams
{
    vec3 LightRight;
    float Distance; /**< Metres from the camera past which nothing is shadowed. */
    vec3 LightUp;
    float FilterRadius; /**< In texels of the shadow map. */
    /**
     * Center of each cascade and half its side in metres; a half side of zero ends the list. As many as
     * FShadowSettings::MaxCascades on the CPU, written as a number for the reflection of the block.
     */
    vec4 Cascades[4];
};

/**
 * @struct FAntiAliasingParams
 * @brief What the anti-aliasing filters are tuned with.
 */
struct FAntiAliasingParams
{
    float FxaaEdgeThreshold; /**< Smallest contrast FXAA treats as an edge. */
    float FxaaSubpixel;      /**< How much FXAA softens details thinner than a pixel. */
    float TaaBlend;          /**< Weight of the new image; one when there is no history to reuse. */
    float TaaClampSigma;     /**< Deviations from its neighbours a past colour may keep. */
};

layout( std140, binding = 0 ) uniform LumenRasterFrame
{
    mat4 ViewProjection; /**< World to clip space, reversed depth: of the camera, or of the cascade being drawn. */
    FCameraParams Camera;
    FSunParams Sun;
    FSkyParams Sky;
    FCloudParams Clouds;
    FResolveParams Resolve; /**< Extent of the image the program draws, its scale to the target and the exposure. */
    FShadowParams Shadow;
    FAntiAliasingParams AntiAliasing;
    mat4 World;             /**< Object to world space of the draw. */
    FPackedSurface Surface; /**< Surface of the draw. */
    /** Object space of the draw to the clip space of the previous image; for the sky, objects are world directions. */
    mat4 PreviousClipFromObject;
}
Frame;

/** Largest radiance stored in the half-float scene image (its maximum is 65504). */
const float RasterMaxRadiance = 65000.0;

/* */

/**
 * @brief Opaque texel of the scene image that holds InRadiance, limited to what the image can store.
 */
vec4 StoredRadiance ( const vec3 InRadiance )
{
    return vec4( min( InRadiance, vec3( RasterMaxRadiance ) ), 1.0 );
}

#endif // LUMEN_RASTER_FRAME_PARAMS_GLSL
