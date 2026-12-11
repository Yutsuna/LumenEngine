/**
 * @file FrameParams.glsl
 * @brief Per-frame parameter block (std140, 240 bytes), grouped by concern.
 * @details Mirrored member by member by FPathTracingParams in Renderer/PathTracing/PathTracingConstants.hpp.
 *          std140 rounds every struct below to a multiple of 16 bytes: a scalar placed after a vec3 fills
 *          its fourth lane, and trailing Padding* members make the remaining slack explicit.
 *
 *          Offsets: Camera 0, Sun 64, Sky 96, Clouds 144, Integrator 176, Scene 208, Resolve 224.
 */

#ifndef LUMEN_PT_LAYOUT_FRAME_PARAMS_GLSL
#define LUMEN_PT_LAYOUT_FRAME_PARAMS_GLSL

#include <Lumen/PathTracing/Layout/Contract.glsl>

/** Pinhole camera. Forward, Right and Up are unit vectors forming a right-handed basis. */
struct FCameraParams
{
    vec3  Position;
    float TanHalfFovY;
    vec3  Forward;
    float AspectRatio;
    vec3  Right;
    float PaddingRight;
    vec3  Up;
    float PaddingUp;
};

/**
 * Directional sun. Irradiance is the solar irradiance measured perpendicular to the rays (units of
 * radiance times steradian); the disc radiance is Irradiance / SolidAngle. SolidAngle is computed on the
 * CPU in double precision: 1 - CosAngularRadius loses most of its digits in float.
 */
struct FSunParams
{
    vec3  Direction;
    float CosAngularRadius;
    vec3  Irradiance;
    float SolidAngle;
};

/** Sky gradient: radiance at the zenith, at the horizon, and below the horizon. */
struct FSkyParams
{
    vec3  ZenithRadiance;
    float PaddingZenith;
    vec3  HorizonRadiance;
    float PaddingHorizon;
    vec3  GroundRadiance;
    float PaddingGround;
};

/** Single analytic cloud layer. Altitude and Thickness are metres, WindOffset is metres of drift. */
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

/** Integrator budget and numerical tolerances. */
struct FIntegratorParams
{
    uint  SampleIndex;          /**< Decorrelates the random stream from frame to frame. */
    uint  HistoryCount;         /**< Samples already averaged in the history texture; 0 discards it. */
    uint  MaxBounces;
    uint  RussianRouletteDepth;
    float RayEpsilon;
    float MaxRadiance;
    float PaddingA;
    float PaddingB;
};

/** Element counts of the scene buffers. */
struct FSceneCounts
{
    uint NodeCount;
    uint TriangleCount;
    uint SurfaceCount;
    uint EmissiveCount;
};

/** Accumulation resolution, scale to the output target, and exposure applied by the resolve stage. */
struct FResolveParams
{
    vec2  InternalExtent;
    float RenderScale;
    float Exposure;
};

layout( std140, binding = LUMEN_PT_BINDING_FRAME_PARAMS ) uniform LumenPathTracingFrame
{
    FCameraParams     Camera;
    FSunParams        Sun;
    FSkyParams        Sky;
    FCloudParams      Clouds;
    FIntegratorParams Integrator;
    FSceneCounts      Scene;
    FResolveParams    Resolve;
} Frame;

#endif // LUMEN_PT_LAYOUT_FRAME_PARAMS_GLSL
