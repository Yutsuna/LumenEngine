/**
 * @file FrameParams.glsl
 * @brief Per-frame parameter block (std140, 496 bytes), grouped by concern.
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
 * @brief What the image needs to reuse the past: the camera of the previous image (same field of view and
 *        aspect ratio as the current one, a change of either discards the history) and how many samples a
 *        pixel may keep when its history is carried to a new view.
 */
struct FHistoryParams
{
    vec3 PreviousPosition;
    uint HistoryCount; /**< Most samples a pixel may keep when it is reprojected; 0 discards the history. */
    vec3 PreviousForward;
    uint Flags; /**< LUMEN_PT_HISTORY_* bits: what changed since the traced slot was last updated. */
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
 * @brief Resolution of the image traced, its scale to the output target, and exposure applied when presenting it.
 */
struct FResolveParams
{
    vec2 InternalExtent;
    float RenderScale;
    float Exposure;
};

/**
 * @struct FDenoiseParams
 * @brief Settings of the denoiser: the C++ pass rewrites Step and bFirstPass before each wavelet pass.
 */
struct FDenoiseParams
{
    int Step;             /**< Spacing in pixels between the taps: a multiple of LUMEN_PT_SLOT_SIDE after the first pass. */
    uint bFirstPass;      /**< Whether the input is unfiltered: noise not known yet is then measured across neighbours. */
    float LuminanceSigma; /**< Edge-stopping strength on illumination, in standard deviations of the estimate. */
    float PaddingA;
};

/**
 * @struct FSlotView
 * @brief Camera a slot was last traced from.
 */
struct FSlotView
{
    vec3 Position;
    float PaddingPosition;
    vec3 Forward;
    float PaddingForward;
    vec3 Right;
    float PaddingRight;
};

/**
 * @struct FSlotParams
 * @brief State of the four slots, and the one being traced or filtered.
 */
struct FSlotParams
{
    FSlotView Views[4];
    ivec4 Copies; /**< Which of its two copies holds the current history of each slot. */
    int Slot;     /**< Slot the dispatch works on. */
    int NextCopy; /**< Copy a reprojection of that slot writes. */
    uint Round;   /**< Number of times the four slots were visited: alternates choices from one visit to the next. */
    uint Flags;   /**< LUMEN_PT_SLOTS_* bits. */
};

/**
 * @struct FSamplingParams
 * @brief How the paths choose lights and widen the reflections they cannot sample well.
 */
struct FSamplingParams
{
    float SunShare;       /**< Share of the next-event samples given to the sun when emitters can be sampled too. */
    uint LightCandidates; /**< Emitter points the first vertex of a path compares before it traces a shadow ray to one. */
    float Regularization; /**< Least roughness (alpha) of the lobes a path meets after a rough one (PathIntegrator.glsl). */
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
    FSlotParams Slots;
    FSamplingParams Sampling;
}
Frame;

#endif // LUMEN_PT_LAYOUT_FRAME_PARAMS_GLSL
