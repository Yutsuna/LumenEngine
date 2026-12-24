/**
 * @file RasterFrameParams.hpp
 * @brief CPU mirror of the constant block of the raster programs, `LumenRasterFrame` in GLSL.
 */

#pragma once

#include <Maths/Matrix.hpp>
#include <Renderer/Lighting/ShadingParams.hpp>

#include <cstddef>

namespace Lumen
{

namespace Raster
{

    /**
     * @struct FRasterFrameParams
     * @brief The members up to Resolve are written once per program and frame; World and Surface once per draw.
     */
    struct FRasterFrameParams final
    {
        Maths::FMat4x4f ViewProjection = Maths::FMat4x4f::Identity(); /**< World to clip space, reversed depth. */
        Lighting::FCameraParams Camera{};
        Lighting::FSunParams Sun{};
        Lighting::FSkyParams Sky{};
        Lighting::FCloudParams Clouds{};
        Lighting::FResolveParams Resolve{};
        Maths::FMat4x4f World = Maths::FMat4x4f::Identity(); /**< Object to world space of the draw. */
        Lighting::FPackedSurface Surface{};                  /**< Surface of the draw. */
    };

    static_assert( offsetof( FRasterFrameParams, Camera ) == 64ULL );
    static_assert( offsetof( FRasterFrameParams, Sun ) == 112ULL );
    static_assert( offsetof( FRasterFrameParams, Sky ) == 144ULL );
    static_assert( offsetof( FRasterFrameParams, Clouds ) == 176ULL );
    static_assert( offsetof( FRasterFrameParams, Resolve ) == 208ULL );
    static_assert( offsetof( FRasterFrameParams, World ) == 224ULL );
    static_assert( offsetof( FRasterFrameParams, Surface ) == 288ULL );
    static_assert( sizeof( FRasterFrameParams ) == 336ULL );

} // namespace Raster

} // namespace Lumen
