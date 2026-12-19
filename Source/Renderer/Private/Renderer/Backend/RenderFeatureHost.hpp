/**
 * @file RenderFeatureHost.hpp
 * @brief Private implementation of the neutral feature host, frame builder and pass encoder.
 */

#pragma once

#include <Renderer/Execution/RenderFeature.hpp>

#include <Templates/Pair.hpp>

#include <RHI/Bindings/IRHIBindingLayout.hpp>
#include <RHI/Bindings/IRHIBindingSet.hpp>
#include <RHI/Device/IRHIDevice.hpp>
#include <RHI/Pipelines/IRHIPipeline.hpp>
#include <RHI/Pipelines/IRHIPipelineLayout.hpp>
#include <RHI/Resources/IRHIBuffer.hpp>
#include <RHI/Resources/IRHISampler.hpp>
#include <RHI/Resources/IRHITexture.hpp>
#include <RHI/Resources/IRHITextureView.hpp>
#include <RHI/Shaders/IRHIShader.hpp>

namespace Lumen
{

/**
 * @struct FRenderTextureObject
 * @brief Opaque texture plus the private committed barrier state.
 */
struct FRenderTextureObject final : IRenderOpaqueObject
{
    explicit FRenderTextureObject ( TSharedRef<RHI::IRHITexture> InTexture,
                                    RHI::ERHIResourceState InState = RHI::ERHIResourceState::Common ) noexcept;

    TSharedRef<RHI::IRHITexture> Texture;
    RHI::ERHIResourceState CommittedState;
};

/**
 * @struct FRenderTextureViewObject
 * @brief Opaque texture view plus its owning texture.
 */
struct FRenderTextureViewObject final : IRenderOpaqueObject
{
    FRenderTextureViewObject ( TSharedRef<RHI::IRHITextureView> InView, TSharedPtr<FRenderTextureObject> InTexture ) noexcept;

    TSharedRef<RHI::IRHITextureView> View;
    TSharedPtr<FRenderTextureObject> Texture;
};

/**
 * @struct FRenderBufferObject
 * @brief Opaque CPU-writable buffer.
 */
struct FRenderBufferObject final : IRenderOpaqueObject
{
    explicit FRenderBufferObject ( TSharedRef<RHI::IRHIBuffer> InBuffer ) noexcept;

    TSharedRef<RHI::IRHIBuffer> Buffer;
};

/**
 * @struct FRenderShaderObject
 * @brief Opaque shader object.
 */
struct FRenderShaderObject final : IRenderOpaqueObject
{
    explicit FRenderShaderObject ( TSharedRef<RHI::IRHIShader> InShader ) noexcept;

    TSharedRef<RHI::IRHIShader> Shader;
};

/**
 * @struct FRenderSamplerObject
 * @brief Opaque sampler object.
 */
struct FRenderSamplerObject final : IRenderOpaqueObject
{
    explicit FRenderSamplerObject ( TSharedRef<RHI::IRHISampler> InSampler ) noexcept;

    TSharedRef<RHI::IRHISampler> Sampler;
};

/**
 * @struct FRenderBindingLayoutObject
 * @brief Opaque binding layout object.
 */
struct FRenderBindingLayoutObject final : IRenderOpaqueObject
{
    explicit FRenderBindingLayoutObject ( TSharedRef<RHI::IRHIBindingLayout> InLayout ) noexcept;

    TSharedRef<RHI::IRHIBindingLayout> Layout;
};

/**
 * @struct FRenderPipelineLayoutObject
 * @brief Opaque pipeline layout object.
 */
struct FRenderPipelineLayoutObject final : IRenderOpaqueObject
{
    explicit FRenderPipelineLayoutObject ( TSharedRef<RHI::IRHIPipelineLayout> InLayout ) noexcept;

    TSharedRef<RHI::IRHIPipelineLayout> Layout;
};

/**
 * @struct FRenderPipelineObject
 * @brief Opaque graphics pipeline object.
 */
struct FRenderPipelineObject final : IRenderOpaqueObject
{
    explicit FRenderPipelineObject ( TSharedRef<RHI::IRHIPipeline> InPipeline, USize InBindingLayoutCount ) noexcept;

    TSharedRef<RHI::IRHIPipeline> Pipeline;
    USize BindingLayoutCount = 0ULL;
};

/**
 * @struct FRenderBindingSetObject
 * @brief Opaque binding set object.
 */
struct FRenderBindingSetObject final : IRenderOpaqueObject
{
    explicit FRenderBindingSetObject ( TSharedRef<RHI::IRHIBindingSet> InSet ) noexcept;

    TSharedRef<RHI::IRHIBindingSet> Set;
};

/**
 * @struct FRenderPendingState
 * @brief One deferred state update applied when the frame is committed.
 */
struct FRenderPendingState final
{
    FRenderPendingState ( TSharedPtr<FRenderTextureObject> InTexture, RHI::ERHIResourceState InState ) noexcept;

    TSharedPtr<FRenderTextureObject> Texture;
    RHI::ERHIResourceState State;
};

/**
 * @class FRenderFeatureHost
 * @brief Adapts neutral feature factories to the private RHI device.
 */
class FRenderFeatureHost final : public IRenderFeatureHost
{
public:

    FRenderFeatureHost ( TSharedRef<RHI::IRHIDevice> InDevice, Bool bInSoftwareAdapter, FString InDeviceName ) noexcept;

public:

    /** @return The device capabilities. */
    [[nodiscard]] const FRenderHostCapabilities &GetCapabilities () const noexcept override;

    /** @brief Creates a shader from the given description. */
    [[nodiscard]] TRenderExtensionExpected<FRenderShaderRef> CreateShader ( const FRenderShaderDesc &InDesc ) noexcept override;

    /** @brief Creates a sampler from the given description. */
    [[nodiscard]] TRenderExtensionExpected<FRenderSamplerRef>
    CreateSampler ( const FRenderSamplerDesc &InDesc ) noexcept override;

    /** @brief Creates a binding layout from the given description. */
    [[nodiscard]] TRenderExtensionExpected<FRenderBindingLayoutRef>
    CreateBindingLayout ( const FRenderBindingLayoutDesc &InDesc ) noexcept override;

    /** @brief Creates a pipeline layout from the given description. */
    [[nodiscard]] TRenderExtensionExpected<FRenderPipelineLayoutRef>
    CreatePipelineLayout ( const FRenderPipelineLayoutDesc &InDesc ) noexcept override;

    /** @brief Creates a graphics pipeline from the given description. */
    [[nodiscard]] TRenderExtensionExpected<FRenderPipelineRef>
    CreateGraphicsPipeline ( const FRenderGraphicsPipelineDesc &InDesc ) noexcept override;

    /** @brief Creates a texture from the given description. */
    [[nodiscard]] TRenderExtensionExpected<FRenderTextureRef>
    CreateTexture ( const FRenderTextureDesc &InDesc ) noexcept override;

    /** @brief Creates a CPU-writable vertex/index buffer. */
    [[nodiscard]] TRenderExtensionExpected<FRenderBufferRef> CreateBuffer ( const FRenderBufferDesc &InDesc ) noexcept override;

    /** @brief Copies bytes into the buffer through a transient mapping. */
    [[nodiscard]] FRenderExtensionExpected
    WriteBuffer ( const FRenderBufferRef &InBuffer, USize InOffset, TSpan<const Byte> InBytes ) noexcept override;

    /** @brief Stages tightly packed texels, copies them to mip 0 and waits for the copy. */
    [[nodiscard]] FRenderExtensionExpected WriteTexture ( const FRenderTextureRef &InTexture,
                                                          TSpan<const Byte> InTexels ) noexcept override;

    /** @brief Creates a texture view from the given texture. */
    [[nodiscard]] TRenderExtensionExpected<FRenderTextureViewRef>
    CreateTextureView ( const FRenderTextureRef &InTexture ) noexcept override;

    /** @brief Creates a binding set from the given layout. */
    [[nodiscard]] TRenderExtensionExpected<FRenderBindingSetRef>
    CreateBindingSet ( const FRenderBindingLayoutRef &InLayout ) noexcept override;

    /** @brief Writes binding data to the given binding set. */
    [[nodiscard]] FRenderExtensionExpected WriteBindingSet ( const FRenderBindingSetRef &InSet,
                                                             TSpan<const FRenderBindingWrite> InWrites ) noexcept override;

    /** @brief Creates a frame builder with the given capacities. */
    [[nodiscard]] TUniquePtr<IRenderFrameBuilder>
    CreateFrameBuilder ( const FRenderFrameCapacities &InCapacities ) noexcept override;

public:

    /** @brief Applies deferred barrier states after the frame was accepted. */
    void CommitStates () noexcept;

    /** @brief Drops deferred states from a frame that was rejected before submission. */
    void DiscardStates () noexcept;

    /** @brief Wraps an internally owned target into opaque feature references. */
    [[nodiscard]] TPair<FRenderTextureRef, FRenderTextureViewRef>
    WrapExternalTexture ( TSharedRef<RHI::IRHITexture> InTexture, TSharedRef<RHI::IRHITextureView> InView ) noexcept;

    /** @brief Queues a state update for CommitStates. */
    void QueueState ( TSharedPtr<FRenderTextureObject> InTexture, RHI::ERHIResourceState InState ) noexcept;

    [[nodiscard]] RHI::IRHIDevice &GetDevice () const noexcept;

private:

    /**
     * @struct FCachedExternalWrap
     * @brief One cached opaque wrapping of an externally owned texture/view pair.
     */
    struct FCachedExternalWrap final
    {
        RHI::IRHITexture *TextureKey  = nullptr;
        RHI::IRHITextureView *ViewKey = nullptr;
        FRenderTextureRef Texture;
        FRenderTextureViewRef View;
    };

    TSharedRef<RHI::IRHIDevice> Device;
    FRenderHostCapabilities Capabilities;
    TVector<FRenderPendingState> PendingStates;

    /** @brief Bounded round-robin cache so steady-state frames do not allocate wrappers. */
    TArray<FCachedExternalWrap, 4U> ExternalWrapCache{};
    USize NextExternalWrapSlot = 0ULL;
};

/** @brief Casts an opaque feature ref to its private implementation. */
template <typename TType> [[nodiscard]] TType *AsOpaque ( const TSharedPtr<IRenderOpaqueObject> &InRef ) noexcept;

} // namespace Lumen

#include "Inline/RenderFeatureHost.inl"
