/**
 * @file PathTracingPipelines.hpp
 * @brief Compute kernels and present pipeline of the path tracer, and the one layout they share.
 */

#pragma once

#include <Core/CoreTypes.hpp>
#include <Memory/Span.hpp>
#include <RHI/Bindings/IRHIBindingLayout.hpp>
#include <RHI/Pipelines/IRHIPipeline.hpp>
#include <RHI/Pipelines/IRHIPipelineLayout.hpp>
#include <RHI/Resources/IRHISampler.hpp>
#include <RHI/Types/RHIShaderStage.hpp>
#include <Renderer/Execution/RenderFrameTypes.hpp>
#include <Renderer/Frame/RenderFrameContracts.hpp>
#include <Renderer/PathTracing/PathTracingTargets.hpp>
#include <Templates/Expected.hpp>
#include <Templates/Vector.hpp>

namespace Lumen
{

namespace RHI
{

    class IRHIDevice;

} // namespace RHI

namespace PathTracing
{

    /** Binding sets of every path tracing pipeline: the scene buffers, then the textures and images. */
    inline constexpr UInt32 SceneBindingSetIndex  = 0U;
    inline constexpr UInt32 TargetBindingSetIndex = 1U;

    /** Stages that read the frame parameter block. */
    inline constexpr RHI::ERHIShaderStage FrameParamStages = RHI::ERHIShaderStage::AllGraphics | RHI::ERHIShaderStage::Compute;

    /**
     * @class FPTPipelines
     * @brief Owns the pipelines of the path tracer.
     * @details Every stage is given the same binding sets and declares only what it reads: one layout serves them all.
     */
    class FPTPipelines final
    {
    public:

        /** @brief Validates the compiled stages against the device and the C++ contract, then creates the pipelines. */
        [[nodiscard]] static TExpected<FPTPipelines, FRendererError> Create ( RHI::IRHIDevice &InDevice,
                                                                              const FRenderPathTracingShaderSet &InShaders,
                                                                              TSpan<const UInt32> InSceneSlots ) noexcept;

        FPTPipelines ( const FPTPipelines & )           = delete;
        FPTPipelines &operator=( const FPTPipelines & ) = delete;
        FPTPipelines ( FPTPipelines && )                = default;
        FPTPipelines &operator=( FPTPipelines && )      = default;
        ~FPTPipelines ()                                = default;

    public:

        [[nodiscard]] const TSharedRef<RHI::IRHIPipeline> &GetKernel ( EPathTracingKernel InKernel ) const noexcept;
        [[nodiscard]] const TSharedRef<RHI::IRHIPipeline> &GetPresent () const noexcept;
        [[nodiscard]] const TSharedRef<RHI::IRHIBindingLayout> &GetSceneLayout () const noexcept;
        [[nodiscard]] const FPTTargetLayout &GetTargetLayout () const noexcept;

    private:

        FPTPipelines ( TSharedRef<RHI::IRHIBindingLayout> InSceneLayout,
                       FPTTargetLayout InTargetLayout,
                       TVector<TSharedRef<RHI::IRHIPipeline>> InKernels,
                       TSharedRef<RHI::IRHIPipeline> InPresent ) noexcept;

    private:

        TSharedRef<RHI::IRHIBindingLayout> SceneLayout;
        FPTTargetLayout TargetLayout;
        TVector<TSharedRef<RHI::IRHIPipeline>> Kernels; /**< Indexed by EPathTracingKernel. */
        TSharedRef<RHI::IRHIPipeline> Present;
    };

} // namespace PathTracing

} // namespace Lumen

#include "Inline/PathTracingPipelines.inl"
