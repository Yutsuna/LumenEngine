/**
 * @file RasterFrameParams.hpp
 * @brief CPU mirror of the constant block of the raster programs, `LumenRasterFrame` in GLSL.
 */

#pragma once

#include <Maths/Matrix.hpp>
#include <Maths/Vec.hpp>
#include <Renderer/Execution/RenderSettings.hpp>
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
     * @struct FRasterFrameParams
     * @brief The members up to Shadow are written once per program and frame; World and Surface once per draw.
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
        Maths::FMat4x4f World = Maths::FMat4x4f::Identity(); /**< Object to world space of the draw. */
        Lighting::FPackedSurface Surface{};                  /**< Surface of the draw. */
    };

    static_assert( offsetof( FRasterFrameParams, Camera ) == 64ULL );
    static_assert( offsetof( FRasterFrameParams, Sun ) == 112ULL );
    static_assert( offsetof( FRasterFrameParams, Sky ) == 144ULL );
    static_assert( offsetof( FRasterFrameParams, Clouds ) == 176ULL );
    static_assert( offsetof( FRasterFrameParams, Resolve ) == 208ULL );
    static_assert( offsetof( FRasterFrameParams, Shadow ) == 224ULL );
    static_assert( offsetof( FRasterFrameParams, World ) == 320ULL );
    static_assert( offsetof( FRasterFrameParams, Surface ) == 384ULL );
    static_assert( sizeof( FRasterFrameParams ) == 432ULL );

} // namespace Raster

} // namespace Lumen
