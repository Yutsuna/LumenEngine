/**
 * @file RasterFrameParams.hpp
 * @brief CPU mirror of the constant block of the raster programs, `LumenRasterFrame` in GLSL.
 */

#pragma once

#include <Maths/Matrix.hpp>
#include <Maths/Vec.hpp>
#include <Renderer/Execution/RenderSettings.hpp>
#include <Renderer/Frame/RenderFrameContracts.hpp>
#include <Renderer/Lighting/ShadingParams.hpp>
#include <Templates/Array.hpp>

#include <cstddef>

namespace Lumen
{

namespace Raster
{

    /**
     * @struct FShadowParams
     * @brief Where the cascades of the sun shadow lie, in the space of the light; the sun direction completes its basis.
     */
    struct FShadowParams final
    {
        Maths::FVec3f LightRight;
        Float32 Distance = 0.0F; /**< Metres from the camera past which nothing is shadowed. */
        Maths::FVec3f LightUp;
        Float32 FilterRadius = 0.0F; /**< In texels of the shadow map. */
        /** Center of each cascade and half its side in metres; a half side of zero ends the list. */
        TArray<Maths::FVec4f, FShadowSettings::MaxCascades> Cascades{};
    };

    static_assert( offsetof( FShadowParams, LightRight ) == 0ULL );
    static_assert( offsetof( FShadowParams, Distance ) == 12ULL );
    static_assert( offsetof( FShadowParams, LightUp ) == 16ULL );
    static_assert( offsetof( FShadowParams, FilterRadius ) == 28ULL );
    static_assert( offsetof( FShadowParams, Cascades ) == 32ULL );
    static_assert( sizeof( FShadowParams ) == 96ULL );

    /**
     * @struct FAntiAliasingParams
     * @brief What the anti-aliasing filters are tuned with.
     */
    struct FAntiAliasingParams final
    {
        Float32 FxaaEdgeThreshold = 0.0F; /**< Smallest contrast FXAA treats as an edge. */
        Float32 FxaaSubpixel      = 0.0F; /**< How much FXAA softens details thinner than a pixel. */
        Float32 TaaBlend          = 1.0F; /**< Weight of the new image; one when there is no history to reuse. */
        Float32 TaaClampSigma     = 0.0F; /**< Deviations from its neighbours a past colour may keep. */
    };

    static_assert( sizeof( FAntiAliasingParams ) == 16ULL );

    /**
     * @struct FRasterFrameParams
     * @brief The members up to AntiAliasing are written once per program and frame; the following ones once per draw.
     */
    struct FRasterFrameParams final
    {
        Maths::FMat4x4f ViewProjection = Maths::FMat4x4f::Identity(); /**< World to clip space, reversed depth. */
        Lighting::FCameraParams Camera{};
        Lighting::FSunParams Sun{};
        Lighting::FSkyParams Sky{};
        Lighting::FCloudParams Clouds{};
        Lighting::FResolveParams Resolve{};
        FShadowParams Shadow{};
        FAntiAliasingParams AntiAliasing{};
        Maths::FMat4x4f World = Maths::FMat4x4f::Identity(); /**< Object to world space of the draw. */
        Lighting::FPackedSurface Surface{};                  /**< Surface of the draw. */
        /**
         * Object space of the draw to the clip space of the previous image, shifted like the current one so that the two
         * positions differ by motion alone. For the sky, the objects are world directions.
         */
        Maths::FMat4x4f PreviousClipFromObject = Maths::FMat4x4f::Identity();
    };

    /** Most lights the emissive surfaces of a frame stand for; the constant block of their bake holds no more. */
    inline constexpr UInt32 MaxEmitterLights = 16U;

    /**
     * @struct FEmitterLightParams
     * @brief Block of the EmitterLights program, in place of FRasterFrameParams: one sphere light per column of the
     *        texture it writes. A radius of zero ends the list.
     */
    struct FEmitterLightParams final
    {
        TArray<Maths::FVec4f, MaxEmitterLights> PositionRadius{}; /**< World centre of each light and its radius. */
        TArray<Maths::FVec4f, MaxEmitterLights> Radiance{};       /**< Radiance its surface emits. */

        friend constexpr Bool operator==( const FEmitterLightParams &, const FEmitterLightParams & ) noexcept = default;
    };

    static_assert( offsetof( FEmitterLightParams, Radiance ) == 256ULL );
    static_assert( sizeof( FEmitterLightParams ) == FRenderRasterShaderSet::FrameBlockBytes );

    static_assert( offsetof( FRasterFrameParams, Camera ) == 64ULL );
    static_assert( offsetof( FRasterFrameParams, Sun ) == 112ULL );
    static_assert( offsetof( FRasterFrameParams, Sky ) == 144ULL );
    static_assert( offsetof( FRasterFrameParams, Clouds ) == 176ULL );
    static_assert( offsetof( FRasterFrameParams, Resolve ) == 208ULL );
    static_assert( offsetof( FRasterFrameParams, Shadow ) == 224ULL );
    static_assert( offsetof( FRasterFrameParams, AntiAliasing ) == 320ULL );
    static_assert( offsetof( FRasterFrameParams, World ) == 336ULL );
    static_assert( offsetof( FRasterFrameParams, Surface ) == 400ULL );
    static_assert( offsetof( FRasterFrameParams, PreviousClipFromObject ) == 448ULL );
    static_assert( sizeof( FRasterFrameParams ) == 512ULL );

} // namespace Raster

} // namespace Lumen
