/**
 * @file FrameBlocks.glsl
 * @brief Types of the frame members the shared libraries read (std140).
 * @details Contract of the libraries under Lumen/Camera, Lumen/Lighting and Lumen/Material: the program declares a
 *          uniform block instanced Frame before including them, with the members they name among Camera, Sun, Sky,
 *          Clouds and Resolve. Lumen/Lighting/Clouds.glsl also reads a sampler2D named CloudNoise that the program
 *          declares. The CPU mirror is Renderer/Lighting/ShadingParams.hpp.
 */

#ifndef LUMEN_LIGHTING_FRAME_BLOCKS_GLSL
#define LUMEN_LIGHTING_FRAME_BLOCKS_GLSL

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
 * @brief Single analytic cloud layer. Altitude and Thickness are metres, WindOffset is metres of drift. ShadowWeight is read
 *        by the technique that keeps the shadow of the layer in a texture: the weight of the new one over the one kept.
 */
struct FCloudParams
{
    float Altitude;
    float Thickness;
    float Density;
    float Coverage;
    float WindOffset;
    float SeedOffset;
    float ShadowWeight;
    float PaddingShadow;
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

#endif // LUMEN_LIGHTING_FRAME_BLOCKS_GLSL
