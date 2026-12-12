/**
 * @file FrameParams.glsl
 * @brief Per-frame parameter block (std140, 256 bytes), grouped by concern.
 */

#ifndef LUMEN_PT_LAYOUT_FRAME_PARAMS_GLSL
#define LUMEN_PT_LAYOUT_FRAME_PARAMS_GLSL

#include <Lumen/PathTracing/Layout/Contract.glsl>

/**
 * @struct FCameraParams
 * @brief Pinhole camera. Forward and Right are orthonormal; Up completes the right-handed basis as
 *        cross( Right, Forward ) (Camera.glsl), which is why it is not stored.
 */
struct FCameraParams
{
    vec3 Position;
    float TanHalfFovY;
    vec3 Forward;
    float AspectRatio;
    vec3 Right;
    float PaddingRight;
};

/**
 * @struct FHistoryParams
 * @brief What the trace stage needs to reuse the previous frame: the camera that rendered it (same field
 *        of view and aspect ratio as the current one, a change of either discards the history) and how many
 *        of its samples a pixel may keep.
 */
struct FHistoryParams
{
    vec3 PreviousPosition;
    uint HistoryCount; /**< Most samples a pixel may keep from the previous frame; 0 discards the history. */
    vec3 PreviousForward;
    uint Flags; /**< LUMEN_PT_HISTORY_* bits. */
    vec3 PreviousRight;
    float PaddingRight;
};

/**
 * @struct FSunParams
 * @brief Directional sun. Irradiance is the solar irradiance measured perpendicular to the rays (units of
 * radiance times steradian); the disc radiance is Irradiance / SolidAngle. SolidAngle is computed on the
 * CPU in double precision: 1 - CosAngularRadius loses most of its digits in float.
 */
struct FSunParams
{
    vec3 Direction;
    float CosAngularRadius;
    vec3 Irradiance;
    float SolidAngle;
};

/**
 * @struct FSkyParams
 * @brief Sky gradient: radiance at the zenith and at the horizon. Below the horizon the gradient fades to
 *        HorizonRadiance * GroundScale, the light the ground sends back.
 */
struct FSkyParams
{
    vec3 ZenithRadiance;
    float PaddingZenith;
    vec3 HorizonRadiance;
    float GroundScale;
};

/**
 * @struct FCloudParams
 * @brief Single analytic cloud layer. Altitude and Thickness are metres, WindOffset is metres of drift.
 */
struct FCloudParams
{
    float Altitude;
    float Thickness;
    float Density;
    float Coverage;
    float WindOffset;
    float SeedOffset;
    float PaddingA;
    float PaddingB;
};

/**
 * @struct FIntegratorParams
 * @brief Integrator budget and numerical tolerances.
 */
struct FIntegratorParams
{
    uint SampleIndex; /**< Decorrelates the random stream from frame to frame. */
    uint MaxBounces;
    uint RussianRouletteDepth;
    uint NodeCount;     /**< BVH nodes in the scene buffers; 0 means an empty scene. */
    uint EmissiveCount; /**< Emissive triangles listed in the emissive buffer. */
    float RayEpsilon;
    float MaxRadiance;
    float EmissivePower; /**< Sum over emissive triangles of area times emitted luminance. */
};

/**
 * @struct FResolveParams
 * @brief Accumulation resolution, scale to the output target, and exposure applied by the resolve stage.
 */
struct FResolveParams
{
    vec2 InternalExtent;
    float RenderScale;
    float Exposure;
};

/**
 * @struct FDenoiseParams
 * @brief Settings of the post-stage pass being drawn: the C++ pass rewrites them before each draw.
 */
struct FDenoiseParams
{
    uint Pass;            /**< LUMEN_PT_PASS_* value. */
    float StepWidth;      /**< Spacing in texels between the taps of a wavelet pass. */
    float LuminanceSigma; /**< Edge-stopping strength on illumination, in standard deviations of the estimate. */
    float PaddingA;
};

/**
 * @layout(std140, binding = LUMEN_PT_BINDING_FRAME_PARAMS)
 * @brief Uniform buffer holding frame parameters.
 */
layout( std140, binding = LUMEN_PT_BINDING_FRAME_PARAMS ) uniform LumenPathTracingFrame
{
    FCameraParams Camera;
    FHistoryParams History;
    FSunParams Sun;
    FSkyParams Sky;
    FCloudParams Clouds;
    FIntegratorParams Integrator;
    FResolveParams Resolve;
    FDenoiseParams Denoise;
}
Frame;

#endif // LUMEN_PT_LAYOUT_FRAME_PARAMS_GLSL
