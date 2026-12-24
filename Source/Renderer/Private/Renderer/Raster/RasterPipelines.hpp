/**
 * @file RasterPipelines.hpp
 * @brief Graphics pipelines of the raster programs, each with the layouts its contract describes.
 */

#pragma once

#include <Core/CoreTypes.hpp>
#include <Memory/SharedPtr.hpp>
#include <RHI/Bindings/IRHIBindingLayout.hpp>
#include <RHI/Pipelines/IRHIPipeline.hpp>
#include <RHI/Pipelines/IRHIPipelineLayout.hpp>
#include <Renderer/Execution/RenderFrameTypes.hpp>
#include <Renderer/Execution/RenderPipelineState.hpp>
#include <Renderer/Frame/RenderFrameContracts.hpp>
#include <Templates/Expected.hpp>
#include <Templates/Optional.hpp>
#include <Templates/Vector.hpp>

namespace Lumen
{

namespace RHI
{

    class IRHIDevice;

} // namespace RHI

namespace Raster
{

    /**
     * @class FRasterPipelines
     * @brief Owns one pipeline for every raster program, and one per culling mode for the surfaces.
     */
    class FRasterPipelines final
    {
    public:

        /** @brief Validates the compiled programs against the device and their contracts, then creates the pipelines. */
        [[nodiscard]] static TExpected<FRasterPipelines, FRendererError>
        Create ( RHI::IRHIDevice &InDevice, const FRenderRasterShaderSet &InShaders ) noexcept;

        FRasterPipelines ( const FRasterPipelines & )           = delete;
        FRasterPipelines &operator=( const FRasterPipelines & ) = delete;
        FRasterPipelines ( FRasterPipelines && )                = default;
        FRasterPipelines &operator=( FRasterPipelines && )      = default;
        ~FRasterPipelines ()                                    = default;

    public:

        /** @brief Pipeline of a program other than Surface. */
        [[nodiscard]] const TSharedRef<RHI::IRHIPipeline> &Get ( ERenderRasterProgram InProgram ) const noexcept;
        [[nodiscard]] const TSharedRef<RHI::IRHIPipeline> &GetSurface ( ERenderCullMode InCull ) const noexcept;
        /** @brief Layout of the textures of a program that samples some. */
        [[nodiscard]] const TSharedRef<RHI::IRHIBindingLayout> &
        GetBindingLayout ( ERenderRasterProgram InProgram ) const noexcept;

    private:

        FRasterPipelines () noexcept = default;

    private:

        /** Indexed by ERenderRasterProgram; empty for a program that samples no texture. */
        TVector<TOptional<TSharedRef<RHI::IRHIBindingLayout>>> BindingLayouts;
        /** Indexed by ERenderRasterProgram; empty for Surface. */
        TVector<TOptional<TSharedRef<RHI::IRHIPipeline>>> Pipelines;
        TVector<TSharedRef<RHI::IRHIPipeline>> SurfacePipelines; /**< Indexed by ERenderCullMode. */
    };

} // namespace Raster

} // namespace Lumen
