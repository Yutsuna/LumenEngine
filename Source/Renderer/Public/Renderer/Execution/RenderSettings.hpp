/**
 * @file RenderSettings.hpp
 * @brief Every setting of the image, for both techniques: one value shared by the configuration, a session and the console.
 */

#pragma once

#include <RendererExport.hpp>

#include <Core/CoreTypes.hpp>

#include <Parser/ParserError.hpp>

#include <Renderer/Execution/RenderFrameTypes.hpp>

#include <Templates/Expected.hpp>

namespace Lumen
{

/**
 * @struct FImageSettings
 * @brief Resolution and exposure of the image, whatever draws it.
 */
struct FImageSettings final
{
    Float32 RenderScale = 1.0F;  /**< Internal resolution relative to the output, (0, 1]. */
    Float32 Exposure    = 1.0F;  /**< Linear exposure applied before tone mapping, finite and > 0. */
    Bool bAutoExposure  = false; /**< Exposure follows the light of the environment (multiplies Exposure). */

    friend constexpr Bool operator==( const FImageSettings &, const FImageSettings & ) noexcept = default;
};

/**
 * @struct FFxaaSettings
 * @brief Settings of EAntiAliasingMethod::FXAA.
 */
struct FFxaaSettings final
{
    Float32 EdgeThreshold = 0.125F; /**< Smallest contrast that counts as an edge, [0.03, 0.5]. */
    Float32 Subpixel      = 0.75F;  /**< How much details thinner than a pixel are softened, [0, 1]. */

    friend constexpr Bool operator==( const FFxaaSettings &, const FFxaaSettings & ) noexcept = default;
};

/**
 * @struct FTaaSettings
 * @brief Settings of EAntiAliasingMethod::TAA.
 */
struct FTaaSettings final
{
    UInt32 JitterSamples = 8U;    /**< Distinct positions sampled inside a pixel, [2, 32]. */
    Float32 Blend        = 0.1F;  /**< Weight of the new image, (0, 1]. */
    Float32 ClampSigma   = 1.25F; /**< Deviations from its neighbours a past colour may keep: less removes trails, [0.5, 4]. */
    Float32 CutDistance  = 2.0F;  /**< Metres the camera moves in one image to restart the history, finite and > 0. */
    Float32 CutAngle     = 30.0F; /**< Degrees the camera turns in one image to restart the history, (0, 180]. */

    friend constexpr Bool operator==( const FTaaSettings &, const FTaaSettings & ) noexcept = default;
};

/**
 * @struct FAntiAliasingSettings
 * @brief Anti-aliasing method of the image, and the settings of each one. FXAA applies to both techniques, MSAA and TAA to
 *        raster only.
 */
struct FAntiAliasingSettings final
{
    EAntiAliasingMethod Method = EAntiAliasingMethod::MSAA;
    UInt32 Samples             = 4U; /**< Coverage samples of MSAA: 2, 4, 8 or 16, up to the device limit. */
    FFxaaSettings Fxaa{};
    FTaaSettings Taa{};

    friend constexpr Bool operator==( const FAntiAliasingSettings &, const FAntiAliasingSettings & ) noexcept = default;
};

/**
 * @struct FShadowSettings
 * @brief Sun shadows of the raster technique; the path tracer needs none, its shadows come from its rays.
 */
struct FShadowSettings final
{
    /** Most shadow maps a frame may split its distance into. */
    static constexpr UInt32 MaxCascades = 4U;

    Bool bEnabled        = true;
    UInt32 Resolution    = 2048U;  /**< Side of one cascade in texels, a power of two in [256, 8192]. */
    UInt32 Cascades      = 4U;     /**< Shadow maps the distance is split into, [1, MaxCascades]. */
    Float32 Distance     = 100.0F; /**< Metres from the camera past which nothing is shadowed, finite and > 0. */
    Float32 FilterRadius = 1.5F;   /**< Softness of the edges in texels, [0, 4]. */
    /** Images the shadow of the clouds takes to follow the light, whatever bEnabled: 1 follows at once, [1, 64]. */
    UInt32 CloudHistory = 32U;

    friend constexpr Bool operator==( const FShadowSettings &, const FShadowSettings & ) noexcept = default;
};

/**
 * @struct FPathTracingHistorySettings
 * @brief Most samples a pixel keeps of its past when the image changes.
 */
struct FPathTracingHistorySettings final
{
    UInt32 CameraLimit   = 32U; /**< While the camera moves: more is less noise, and blurrier, [1, 1024]. */
    UInt32 LightingLimit = 8U;  /**< While the light changes: the past fades within this many samples, [1, 1024]. */

    friend constexpr Bool operator==( const FPathTracingHistorySettings &,
                                      const FPathTracingHistorySettings & ) noexcept = default;
};

/**
 * @struct FPathTracingDenoiseSettings
 * @brief Settings of the wavelet denoiser, read while FPathTracingDesc::bDenoise is set.
 */
struct FPathTracingDenoiseSettings final
{
    /** Wide passes, 2 or 4: each one doubles the distance it blends over, up to 4 then 16 pixels. */
    UInt32 PassCount = 4U;
    /** Difference of light two pixels may have and still be blended, in deviations of their noise, finite and > 0. */
    Float32 LuminanceSigma = 4.0F;

    friend constexpr Bool operator==( const FPathTracingDenoiseSettings &,
                                      const FPathTracingDenoiseSettings & ) noexcept = default;
};

/**
 * @struct FPathTracingLightSettings
 * @brief How a path samples the lights; the converged image is the same, only its noise changes.
 */
struct FPathTracingLightSettings final
{
    Float32 SunShare  = 0.5F; /**< Share of the shadow rays sent to the sun when the scene also has emitters, [0.01, 0.99]. */
    UInt32 Candidates = 4U;   /**< Emitter points compared before the first shadow ray of a path is traced, [1, 32]. */

    friend constexpr Bool operator==( const FPathTracingLightSettings &, const FPathTracingLightSettings & ) noexcept = default;
};

/**
 * @struct FPathTracingDesc
 * @brief Settings of the path tracing technique.
 */
struct FPathTracingDesc final
{
    UInt32 MaxBounces           = 8U;      /**< Surfaces a path may meet, [1, 32]. */
    UInt32 TargetSamples        = 2048U;   /**< Samples per pixel after which tracing stops, 0 = never. */
    UInt32 RussianRouletteDepth = 3U;      /**< Bounces before a path may end early at random, [0, 32]. */
    Float32 MaxRadiance         = 32.0F;   /**< Brightest indirect light one sample may bring (cuts fireflies), finite and > 0. */
    Float32 RayEpsilon          = 1.0e-4F; /**< Metres a ray starts away from the surface it leaves, (0, 0.1]. */
    Float32 Regularization      = 0.1F;    /**< Least roughness (alpha) of what a path meets after a rough surface, [0, 1]. */
    Bool bAccumulate            = true;    /**< false = one sample per frame, no averaging; TargetSamples is then ignored. */
    Bool bDenoise               = true;    /**< Filters the lighting, guided by how noisy each pixel still is. */
    Bool bInterleave            = true;    /**< Traces one pixel of every 2x2 block per frame; false = every pixel. */
    FPathTracingHistorySettings History{};
    FPathTracingDenoiseSettings Denoise{};
    FPathTracingLightSettings Light{};

    friend constexpr Bool operator==( const FPathTracingDesc &, const FPathTracingDesc & ) noexcept = default;
};

/**
 * @struct FRenderSettings
 * @brief Settings of the image, applied live through FRenderer::RequestSettings and kept across technique switches.
 * @details Shadows describes the raster technique. AntiAliasing keeps the method asked for whatever draws the image;
 *          FRenderFrameStatus::ActiveAntiAliasing tells which one is applied.
 */
struct FRenderSettings
{
    FImageSettings Image{};
    FAntiAliasingSettings AntiAliasing{};
    FShadowSettings Shadows{};
    FPathTracingDesc PathTracing{};

    /** @return InvalidDesc naming the first setting out of its range, its value and that range. */
    [[nodiscard]] RENDERER_EXPORT TExpected<void, FRendererError> Validate () const noexcept;

    friend constexpr Bool operator==( const FRenderSettings &, const FRenderSettings & ) noexcept = default;
};

/** @brief Converts settings that could not be read from a document: InvalidDesc, with the path of the field. */
[[nodiscard]] RENDERER_EXPORT FRendererError ConvertError ( Internal::TErrorTag<FRendererError> InTag,
                                                            const Parser::FParserError &InError ) noexcept;

} // namespace Lumen
