/**
 * @file PathTracingTargets.hpp
 * @brief Path tracing render targets (temporal history, albedo, denoiser ping-pong), their sampling
 *        bindings and state transitions.
 */

#pragma once

#include <Core/CoreTypes.hpp>
#include <RHI/Bindings/IRHIBindingLayout.hpp>
#include <RHI/Bindings/IRHIBindingSet.hpp>
#include <RHI/Resources/IRHISampler.hpp>
#include <RHI/Resources/IRHITexture.hpp>
#include <RHI/Resources/IRHITextureView.hpp>
#include <RHI/Types/RHIExtent.hpp>
#include <RHI/Types/RHIFormat.hpp>
#include <RHI/Types/RHIResourceState.hpp>
#include <Renderer/Execution/RenderFrameTypes.hpp>
#include <Renderer/Frame/RenderFrameContracts.hpp>
#include <Templates/Array.hpp>
#include <Templates/Expected.hpp>
#include <Templates/Optional.hpp>

namespace Lumen
{

namespace RHI
{

    class IRHIDevice;
    class IRHICommandList;

} // namespace RHI

namespace PathTracing
{

    /**
     * @enum EPTTarget
     * @brief Render targets of the path tracer, all at the internal resolution.
     * @details Colour, Geometry and Fast are written by the trace stage and read back by the next frame
     *          (ping-pong by history index); Albedo is rewritten every traced frame; Filter is the ping-pong of
     *          the wavelet passes.
     */
    enum class EPTTarget : USize
    {
        Color0 = 0ULL, /**< Radiance average, history length in alpha. */
        Color1,
        Geometry0, /**< Octahedral normal, camera distance, second moment of the lighting luminance. */
        Geometry1,
        Fast0, /**< Radiance average over the last few frames only: the reference the long history is clamped to. */
        Fast1,
        Albedo,  /**< Demodulation albedo of the surface each pixel shows. */
        Filter0, /**< Filtered lighting, its variance in alpha. */
        Filter1,
        Count,
    };

    inline constexpr USize PTTargetCount = static_cast<USize>( EPTTarget::Count );

    /** @brief Format of one target; also the colour attachment format of the pipelines writing it. */
    [[nodiscard]] RHI::ERHIFormat GetTargetFormat ( EPTTarget InTarget ) noexcept;

    /** @brief Colour, Geometry, Fast or Filter target of one ping-pong index (0 or 1). */
    [[nodiscard]] EPTTarget PingPongTarget ( EPTTarget InFirst, UInt32 InIndex ) noexcept;

    /**
     * @struct FPTTargetLayouts
     * @brief Binding layouts, sampler and reflected texture units the targets are sampled through.
     */
    struct FPTTargetLayouts final
    {
        TSharedRef<RHI::IRHIBindingLayout> HistoryLayout;
        TSharedRef<RHI::IRHIBindingLayout> PostLayout;
        TSharedRef<RHI::IRHISampler> Sampler;
        TArray<UInt32, FRenderPathTracingShaderSet::AccumulateTextureCount> HistorySlots{};
        TArray<UInt32, FRenderPathTracingShaderSet::ResolveTextureCount> PostSlots{};
    };

    /**
     * @class FPTAccumulationTargets
     * @brief Owns the path tracing render targets and every binding set that samples them.
     */
    class FPTAccumulationTargets final
    {
    public:

        [[nodiscard]] static TExpected<FPTAccumulationTargets, FRendererError> Create ( RHI::IRHIDevice &InDevice,
                                                                                        const RHI::FRHIExtent3D &InOutputExtent,
                                                                                        Float32 InRenderScale,
                                                                                        FPTTargetLayouts InLayouts ) noexcept;

        FPTAccumulationTargets ( const FPTAccumulationTargets & )           = delete;
        FPTAccumulationTargets &operator=( const FPTAccumulationTargets & ) = delete;
        FPTAccumulationTargets ( FPTAccumulationTargets && )                = default;
        FPTAccumulationTargets &operator=( FPTAccumulationTargets && )      = default;
        ~FPTAccumulationTargets ()                                          = default;

    public:

        /** @brief Resizes every target when the scaled extent changed; sets OutbResized true on rebuild. */
        [[nodiscard]] TExpected<void, FRendererError>
        Resize ( RHI::IRHIDevice &InDevice, const RHI::FRHIExtent3D &InOutputExtent, Bool &OutbResized ) noexcept;

        /** @brief Emits a resource transition for one target when its tracked state differs. */
        [[nodiscard]] TExpected<void, FRendererError>
        TransitionTo ( RHI::IRHICommandList &InCommandList, EPTTarget InTarget, RHI::ERHIResourceState InAfter ) noexcept;

        [[nodiscard]] const RHI::FRHIExtent3D &GetInternalExtent () const noexcept;
        [[nodiscard]] const TSharedRef<RHI::IRHITextureView> &GetView ( EPTTarget InTarget ) const noexcept;

        /** @brief Trace-stage set sampling the Colour, Geometry and Fast targets of one history index. */
        [[nodiscard]] const TSharedRef<RHI::IRHIBindingSet> &GetHistoryBindingSet ( UInt32 InHistoryIndex ) const noexcept;

        /** @brief Post-stage set reading the Colour target of InHistoryIndex, with its Geometry and the Albedo. */
        [[nodiscard]] const TSharedRef<RHI::IRHIBindingSet> &GetAccumulatedBindingSet ( UInt32 InHistoryIndex ) const noexcept;

        /** @brief Post-stage set reading the Filter target InFilterIndex, with the Geometry of InHistoryIndex and the Albedo. */
        [[nodiscard]] const TSharedRef<RHI::IRHIBindingSet> &GetFilteredBindingSet ( UInt32 InFilterIndex,
                                                                                     UInt32 InHistoryIndex ) const noexcept;

    private:

        struct FTargetTexture final
        {
            TOptional<TSharedRef<RHI::IRHITexture>> Texture;
            TOptional<TSharedRef<RHI::IRHITextureView>> View;
            RHI::ERHIResourceState State = RHI::ERHIResourceState::Common;
        };

        /** History sets (2), accumulated post sets (2), then filtered post sets (filter index * 2 + history index). */
        static constexpr USize BindingSetCount = 8ULL;

        struct FTargetStorage final
        {
            TArray<FTargetTexture, PTTargetCount> Textures{};
            TArray<TOptional<TSharedRef<RHI::IRHIBindingSet>>, BindingSetCount> BindingSets{};
        };

        FPTAccumulationTargets ( FPTTargetLayouts InLayouts,
                                 Float32 InRenderScale,
                                 const RHI::FRHIExtent3D &InInternalExtent ) noexcept;

        [[nodiscard]] static RHI::FRHIExtent3D ComputeInternalExtent ( const RHI::FRHIExtent3D &InOutputExtent,
                                                                       Float32 InRenderScale ) noexcept;

        [[nodiscard]] static TExpected<FTargetStorage, FRendererError> Allocate ( RHI::IRHIDevice &InDevice,
                                                                                  const RHI::FRHIExtent3D &InInternalExtent,
                                                                                  const FPTTargetLayouts &InLayouts ) noexcept;

        FPTTargetLayouts Layouts;
        Float32 RenderScale = 1.0F;
        RHI::FRHIExtent3D InternalExtent{ 1U, 1U, 1U };
        FTargetStorage Storage{};
    };

} // namespace PathTracing

} // namespace Lumen

#include "Inline/PathTracingTargets.inl"
