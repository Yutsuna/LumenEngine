/**
 * @file RenderPassTargets.hpp
 * @brief Textures a pass draws to or samples, with the state each was left in and the barriers between two uses.
 */

#pragma once

#include <Core/CoreTypes.hpp>
#include <Memory/SharedPtr.hpp>
#include <RHI/Commands/RHITransition.hpp>
#include <RHI/Resources/IRHISampler.hpp>
#include <RHI/Resources/IRHITexture.hpp>
#include <RHI/Resources/IRHITextureView.hpp>
#include <RHI/Resources/RHISamplerDesc.hpp>
#include <RHI/Resources/RHITextureDesc.hpp>
#include <RHI/Resources/RHITextureViewDesc.hpp>
#include <RHI/Types/RHIExtent.hpp>
#include <RHI/Types/RHIFormat.hpp>
#include <RHI/Types/RHIResourceState.hpp>
#include <RHI/Types/RHISampleCount.hpp>
#include <Renderer/Execution/RenderFrameTypes.hpp>
#include <Templates/Expected.hpp>
#include <Templates/Optional.hpp>
#include <Templates/Vector.hpp>

namespace Lumen
{

namespace RHI
{

    class IRHIDevice;
    class IRHICommandList;

} // namespace RHI

/** @brief Vertices of the single triangle that covers a target, placed by the fullscreen vertex stage. */
inline constexpr UInt32 FullscreenTriangleVertexCount = 3U;

/**
 * @brief Describes a texture a pass draws to and later passes may sample.
 * @details A depth format gives a depth attachment cleared to the far plane, any other format a color one.
 * @param InSampleCount Samples per texel; the device refuses more than it supports for the format.
 */
[[nodiscard]] RHI::FRHITextureDesc
MakeAttachmentDesc ( const RHI::FRHIExtent3D &InExtent,
                     RHI::ERHIFormat InFormat,
                     RHI::ERHISampleCount InSampleCount = RHI::ERHISampleCount::Count1 ) noexcept;

/** @brief Extent an image is shaded at for a target of InOutputExtent: scaled by InRenderScale, at least one pixel. */
[[nodiscard]] RHI::FRHIExtent3D ComputeInternalExtent ( const RHI::FRHIExtent3D &InOutputExtent, Float32 InRenderScale ) noexcept;

/**
 * @brief Creates a sampler of the first mip level, with one filter and one address mode.
 * @param InCompare With a function, a read returns how much of the filtered depth passes it instead of the depth.
 */
[[nodiscard]] TExpected<TSharedRef<RHI::IRHISampler>, FRendererError>
CreatePassSampler ( RHI::IRHIDevice &InDevice,
                    RHI::ERHISamplerFilter InFilter,
                    RHI::ERHISamplerAddressMode InAddressMode,
                    const TOptional<RHI::ERHICompareFunction> &InCompare = {} ) noexcept;

/**
 * @struct FRenderPassTarget
 * @brief One texture, the view of all of it, and the state the commands recorded so far leave it in.
 */
struct FRenderPassTarget final
{
    /**
     * @brief Creates the texture, in the initial state of its description, then the view of all of it.
     * @param InViewType Shape the shaders read it as: a one layer array stays an array.
     */
    [[nodiscard]] static TExpected<FRenderPassTarget, FRendererError>
    Create ( RHI::IRHIDevice &InDevice,
             const RHI::FRHITextureDesc &InDesc,
             RHI::ERHITextureViewType InViewType = RHI::ERHITextureViewType::Texture2D ) noexcept;

    TOptional<TSharedRef<RHI::IRHITexture>> Texture;
    TOptional<TSharedRef<RHI::IRHITextureView>> View;
    RHI::ERHIResourceState State = RHI::ERHIResourceState::Common;
};

/**
 * @class FRenderPassTransitions
 * @brief Gathers the state changes a command needs, and records them in a single barrier.
 */
class FRenderPassTransitions final
{
public:

    /**
     * @brief Queues the change of a target to the state the next command uses it in.
     * @details A target already in that state needs no barrier, except between two unordered accesses, which the state
     *          alone does not order.
     */
    void Queue ( FRenderPassTarget &InOutTarget, RHI::ERHIResourceState InAfter ) noexcept;

    /** @brief Records what was queued, if anything, and starts over. */
    [[nodiscard]] TExpected<void, FRendererError> Record ( RHI::IRHICommandList &InCommandList ) noexcept;

private:

    TVector<RHI::FRHITransition> Queued;
};

} // namespace Lumen
