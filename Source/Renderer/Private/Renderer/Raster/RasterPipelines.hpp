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
#include <RHI/Types/RHISampleCount.hpp>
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
     * @struct FSceneLayout
     * @brief What the surfaces and the sky are drawn into, which the anti-aliasing decides.
     */
    struct FSceneLayout final
    {
        RHI::ERHISampleCount Samples = RHI::ERHISampleCount::Count1; /**< Above one with MSAA. */
        Bool bVelocity               = false; /**< Also writes the screen motion of every pixel, for TAA. */

        friend constexpr Bool operator==( const FSceneLayout &, const FSceneLayout & ) noexcept = default;
    };

    /**
     * @struct FGlassPipelines
     * @brief The three draws of a glass surface, for one culling mode.
     */
    struct FGlassPipelines final
    {
        TSharedRef<RHI::IRHIPipeline> Refraction;   /**< Replaces the sky behind with the bent one. */
        TSharedRef<RHI::IRHIPipeline> Transmission; /**< Multiplies what lies behind by what the glass lets through. */
        TSharedRef<RHI::IRHIPipeline> Reflection;   /**< Adds what the surface itself sends: the surface program. */
    };

    /**
     * @struct FScenePipelines
     * @brief Pipelines of the programs that draw the scene, for one layout of its targets.
     */
    struct FScenePipelines final
    {
        FSceneLayout Layout{};
        TVector<TSharedRef<RHI::IRHIPipeline>> Surface; /**< Indexed by ERenderCullMode. */
        TSharedRef<RHI::IRHIPipeline> Sky;
        TVector<FGlassPipelines> Glass; /**< Indexed by ERenderCullMode. */
    };

    /**
     * @struct FFullscreenProgram
     * @brief The pipeline of a program that shades every pixel of a target, with the layout of its textures.
     */
    struct FFullscreenProgram final
    {
        TOptional<TSharedRef<RHI::IRHIBindingLayout>> BindingLayout; /**< Empty when the program samples nothing. */
        TSharedRef<RHI::IRHIPipeline> Pipeline;
    };

    /**
     * @brief Validates one compiled program that shades every pixel against the device and its contract, then creates
     *        its pipeline.
     */
    [[nodiscard]] TExpected<FFullscreenProgram, FRendererError> CreateFullscreenProgram (
        RHI::IRHIDevice &InDevice, const FRenderRasterShaderSet &InShaders, ERenderRasterProgram InProgram ) noexcept;

    /**
     * @class FRasterPipelines
     * @brief Owns the pipelines of the programs of the raster technique, the anti-aliasing filter of both techniques
     *        excepted; those of the scene are created for the layout of its targets.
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

        /** @brief Creates the surface, sky and glass pipelines that draw into targets of InLayout. */
        [[nodiscard]] TExpected<FScenePipelines, FRendererError>
        CreateScenePipelines ( RHI::IRHIDevice &InDevice, const FSceneLayout &InLayout ) const noexcept;

        /** @brief Pipeline of a program FScenePipelines does not hold, Fxaa excepted. */
        [[nodiscard]] const TSharedRef<RHI::IRHIPipeline> &Get ( ERenderRasterProgram InProgram ) const noexcept;
        /** @brief Pipeline that draws the depth of the surfaces alone, for a culling mode. */
        [[nodiscard]] const TSharedRef<RHI::IRHIPipeline> &GetSurfaceDepth ( ERenderCullMode InCull ) const noexcept;
        /** @brief Layout of the textures of a program that samples some. */
        [[nodiscard]] const TSharedRef<RHI::IRHIBindingLayout> &
        GetBindingLayout ( ERenderRasterProgram InProgram ) const noexcept;

    private:

        FRasterPipelines () noexcept = default;

    private:

        /** Kept to create the scene pipelines of another layout. */
        FRenderRasterShaderSet Shaders;
        /** Indexed by ERenderRasterProgram; empty for a program that samples no texture. */
        TVector<TOptional<TSharedRef<RHI::IRHIBindingLayout>>> BindingLayouts;
        /** Indexed by ERenderRasterProgram. */
        TVector<TOptional<TSharedRef<RHI::IRHIPipelineLayout>>> PipelineLayouts;
        /** Indexed by ERenderRasterProgram; empty for the programs Get does not return. */
        TVector<TOptional<TSharedRef<RHI::IRHIPipeline>>> Pipelines;
        /** Indexed by ERenderCullMode. */
        TVector<TSharedRef<RHI::IRHIPipeline>> SurfaceDepth;
    };

} // namespace Raster

} // namespace Lumen
