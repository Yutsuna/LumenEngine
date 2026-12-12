/**
 * @file PathTracingTargets.hpp
 * @brief Ping-pong RGBA32Float accumulation render targets and state transitions.
 */

#pragma once

#include <Core/CoreTypes.hpp>
#include <RHI/Bindings/IRHIBindingLayout.hpp>
#include <RHI/Bindings/IRHIBindingSet.hpp>
#include <RHI/Resources/IRHISampler.hpp>
#include <RHI/Resources/IRHITexture.hpp>
#include <RHI/Resources/IRHITextureView.hpp>
#include <RHI/Types/RHIExtent.hpp>
#include <RHI/Types/RHIResourceState.hpp>
#include <Renderer/Execution/RenderFrameTypes.hpp>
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
     * @class FPTAccumulationTargets
     * @brief Owns the double-buffered RGBA32Float accumulation targets and their sampling bindings.
     */
    class FPTAccumulationTargets final
    {
    public:

        [[nodiscard]] static TExpected<FPTAccumulationTargets, FRendererError>
        Create ( RHI::IRHIDevice &InDevice,
                 const RHI::FRHIExtent3D &InOutputExtent,
                 Float32 InRenderScale,
                 TSharedRef<RHI::IRHIBindingLayout> InTextureLayout,
                 TSharedRef<RHI::IRHISampler> InSampler,
                 UInt32 InTextureSlot ) noexcept;

        FPTAccumulationTargets ( const FPTAccumulationTargets & )           = delete;
        FPTAccumulationTargets &operator=( const FPTAccumulationTargets & ) = delete;
        FPTAccumulationTargets ( FPTAccumulationTargets && )                = default;
        FPTAccumulationTargets &operator=( FPTAccumulationTargets && )      = default;
        ~FPTAccumulationTargets ()                                          = default;

    public:

        /** @brief Resizes accumulation textures when the scaled extent changed; sets OutbResized true on rebuild. */
        [[nodiscard]] TExpected<void, FRendererError>
        Resize ( RHI::IRHIDevice &InDevice, const RHI::FRHIExtent3D &InOutputExtent, Bool &OutbResized ) noexcept;

        /** @brief Emits a resource transition for one ping-pong slot when its tracked state differs. */
        [[nodiscard]] TExpected<void, FRendererError>
        TransitionTo ( RHI::IRHICommandList &InCommandList, USize InSlotIndex, RHI::ERHIResourceState InAfter ) noexcept;

        [[nodiscard]] const RHI::FRHIExtent3D &GetInternalExtent () const noexcept;
        [[nodiscard]] const TSharedRef<RHI::IRHITextureView> &GetView ( USize InSlotIndex ) const noexcept;
        [[nodiscard]] const TSharedRef<RHI::IRHIBindingSet> &GetBindingSet ( USize InSlotIndex ) const noexcept;

    private:

        struct FTargetSlot final
        {
            TOptional<TSharedRef<RHI::IRHITexture>> Texture;
            TOptional<TSharedRef<RHI::IRHITextureView>> View;
            TOptional<TSharedRef<RHI::IRHIBindingSet>> SampleBindingSet;
            RHI::ERHIResourceState State = RHI::ERHIResourceState::Common;
        };

        FPTAccumulationTargets ( TSharedRef<RHI::IRHIBindingLayout> InTextureLayout,
                                 TSharedRef<RHI::IRHISampler> InSampler,
                                 UInt32 InTextureSlot,
                                 Float32 InRenderScale,
                                 const RHI::FRHIExtent3D &InInternalExtent ) noexcept;

        [[nodiscard]] static RHI::FRHIExtent3D ComputeInternalExtent ( const RHI::FRHIExtent3D &InOutputExtent,
                                                                       Float32 InRenderScale ) noexcept;

        [[nodiscard]] static TExpected<TArray<FTargetSlot, 2U>, FRendererError>
        AllocateSlots ( RHI::IRHIDevice &InDevice,
                        const RHI::FRHIExtent3D &InInternalExtent,
                        const TSharedRef<RHI::IRHIBindingLayout> &InTextureLayout,
                        const TSharedRef<RHI::IRHISampler> &InSampler,
                        UInt32 InTextureSlot ) noexcept;

        TSharedRef<RHI::IRHIBindingLayout> TextureLayout;
        TSharedRef<RHI::IRHISampler> Sampler;
        UInt32 TextureSlot  = 0U;
        Float32 RenderScale = 1.0F;
        RHI::FRHIExtent3D InternalExtent{ 1U, 1U, 1U };
        TArray<FTargetSlot, 2U> Slots{};
    };

} // namespace PathTracing

} // namespace Lumen

#include "Inline/PathTracingTargets.inl"
