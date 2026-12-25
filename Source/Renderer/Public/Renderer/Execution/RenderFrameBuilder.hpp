/**
 * @file RenderFrameBuilder.hpp
 * @brief Backend-neutral declarative frame graph and pass encoder contracts.
 * @details The graph compiler, barriers and rendering scopes stay in Renderer/Private;
 *          features only declare passes and accesses.
 */

#pragma once

#include <RendererExport.hpp>

#include <Core/CoreTypes.hpp>

#include <Memory/SlotStorage.hpp>
#include <Memory/UniquePtr.hpp>
#include <Renderer/Execution/RenderFeature.hpp>
#include <Renderer/Execution/RenderFrameTypes.hpp>
#include <Renderer/Frame/RenderSceneDepth.hpp>
#include <Templates/Function.hpp>
#include <Templates/Optional.hpp>

namespace Lumen
{

inline constexpr UInt32 InvalidRenderFramePassOrdinal   = 0xFFFFFFFFU;
inline constexpr UInt32 InvalidRenderFrameResourceIndex = 0xFFFFFFFFU;

/**
 * @struct FRenderFramePassHandle
 * @brief Stable declaration ordinal of one pass in a frame graph.
 */
struct FRenderFramePassHandle final
{
    UInt32 Ordinal = InvalidRenderFramePassOrdinal;

    [[nodiscard]] constexpr Bool IsValid () const noexcept
    {
        return Ordinal != InvalidRenderFramePassOrdinal;
    }
};

/** @brief Graph-scoped index and generation identifying one imported resource (Core slot handle). */
using FRenderFrameResourceHandle = FSlotHandle;

/**
 * @struct FRenderFrameCapacities
 * @brief Hard capacities reserved once when a frame graph declaration starts.
 */
struct FRenderFrameCapacities final
{
    USize PassCount              = 0U;
    USize ResourceCount          = 0U;
    USize ReadCountPerPass       = 0U;
    USize WriteCountPerPass      = 0U;
    USize DependencyCountPerPass = 0U;
    USize TransitionCount        = 0U;
};

/**
 * @class IRenderPassEncoder
 * @brief Declarative pass commands. Renderer/Private opens and closes the rendering scope
 *        and records the compiled barriers around them.
 */
class RENDERER_EXPORT IRenderPassEncoder
{
public:

    virtual ~IRenderPassEncoder () noexcept = default;

    [[nodiscard]] virtual FRenderExtensionExpected SetPipeline ( const FRenderPipelineRef &InPipeline ) noexcept         = 0;
    [[nodiscard]] virtual FRenderExtensionExpected BindSet ( UInt32 InSlot, const FRenderBindingSetRef &InSet ) noexcept = 0;
    [[nodiscard]] virtual FRenderExtensionExpected
    SetConstants ( ERenderShaderStage InStage, UInt32 InOffset, TSpan<const Byte> InConstants ) noexcept = 0;

    /** @brief Draws InInstanceCount times the same vertices; the shader tells the instances apart by their index, from 0. */
    [[nodiscard]] virtual FRenderExtensionExpected Draw ( UInt32 InVertexCount, UInt32 InInstanceCount = 1U ) noexcept = 0;

    /**
     * @brief Binds the buffer read by the attributes of one rate; the stride comes from the pipeline.
     * @param InOffset Bytes to skip: whole instances, to start from a later one.
     */
    [[nodiscard]] virtual FRenderExtensionExpected
    SetVertexBuffer ( const FRenderBufferRef &InBuffer,
                      USize InOffset,
                      ERenderVertexInputRate InRate = ERenderVertexInputRate::Vertex ) noexcept = 0;

    /** @brief Binds a UInt32 index buffer. */
    [[nodiscard]] virtual FRenderExtensionExpected SetIndexBuffer ( const FRenderBufferRef &InBuffer,
                                                                    USize InOffset ) noexcept = 0;

    [[nodiscard]] virtual FRenderExtensionExpected SetScissor ( const FRenderRect2D &InRect ) noexcept = 0;

    /** @brief Same as Draw, through the index buffer; InVertexOffset is added to every index. */
    [[nodiscard]] virtual FRenderExtensionExpected
    DrawIndexed ( UInt32 InIndexCount, UInt32 InFirstIndex, Int32 InVertexOffset, UInt32 InInstanceCount = 1U ) noexcept = 0;
};

/**
 * @struct FRenderDepthAttachment
 * @brief Depth texture a pass tests against, of the same extent as its color target.
 */
struct FRenderDepthAttachment final
{
    FRenderTextureViewRef View;
    ERenderLoadOp LoadOp   = ERenderLoadOp::Clear;
    ERenderStoreOp StoreOp = ERenderStoreOp::Store;
    Float32 ClearDepth     = SceneDepthClear; /**< In [0, 1]; read when LoadOp is Clear. */
};

/** @brief Body recorded inside the rendering scope opened by IRenderCompiledFrame::RecordPassScope. */
using FRenderPassBody = TFunction<FRenderExtensionExpected( IRenderPassEncoder & )>;

/**
 * @class IRenderCompiledFrame
 * @brief Compiled frame graph that records one pass with automatic barrier bookkeeping.
 */
class RENDERER_EXPORT IRenderCompiledFrame
{
public:

    virtual ~IRenderCompiledFrame () noexcept = default;

    /**
     * @brief Records all transitions, the rendering scope, the draw and the trailing transitions
     *        for one declared pass. Committed/Pending texture states are maintained privately.
     * @details An empty binding set optional records the pass without binding any set at slot 0; it is
     *          valid only when the pipeline layout declares no binding set, which the compiled frame
     *          enforces with a record failure.
     */
    [[nodiscard]] virtual FRenderExtensionExpected RecordPass ( IRenderPassEncoder &InEncoder,
                                                                UInt32 InPassOrdinal,
                                                                const FRenderPipelineRef &InPipeline,
                                                                const TOptional<FRenderBindingSetRef> &InBindingSet,
                                                                const FRenderTextureViewRef &InTargetView,
                                                                const FRenderExtent3D &InTargetExtent,
                                                                TSpan<const Byte> InConstants ) noexcept = 0;

    /**
     * @brief Same transitions and rendering scope as RecordPass, with a caller-provided body and load operation.
     * @details Post features use ERenderLoadOp::Load to draw over what earlier recording left in the target. Clear fills
     *          it with opaque black.
     * @param InDepth Depth attachment of the pass, which must have declared it as DepthWrite or DepthRead. Its format is the
     *        one of the pipelines drawn in the body.
     */
    [[nodiscard]] virtual FRenderExtensionExpected
    RecordPassScope ( IRenderPassEncoder &InEncoder,
                      UInt32 InPassOrdinal,
                      const FRenderTextureViewRef &InTargetView,
                      const FRenderExtent3D &InTargetExtent,
                      ERenderLoadOp InLoadOp,
                      const FRenderPassBody &InBody,
                      const TOptional<FRenderDepthAttachment> &InDepth = {} ) noexcept = 0;
};

/**
 * @class IRenderFrameBuilder
 * @brief Declarative replacement for the private RHI render graph builder.
 */
class RENDERER_EXPORT IRenderFrameBuilder
{
public:

    virtual ~IRenderFrameBuilder () noexcept = default;

public:

    virtual void Reset () noexcept = 0;

public:

    /** @brief Imports a texture; the private side reads its committed state itself, and leaves it readable by shaders. */
    [[nodiscard]] virtual TRenderExtensionExpected<FRenderFrameResourceHandle>
    Import ( const FRenderTextureRef &InTexture ) noexcept = 0;

    /** @brief Marks the imported target that ends in the presentable state. */
    [[nodiscard]] virtual FRenderExtensionExpected SetTarget ( const FRenderTextureRef &InTexture ) noexcept = 0;

    /** @brief Adds a pass to the frame builder. */
    [[nodiscard]] virtual TRenderExtensionExpected<FRenderFramePassHandle> AddPass ( Bool bHasSideEffects = false ) noexcept = 0;

    /** @brief Reads from a resource in a pass, as ShaderResource or DepthRead. */
    [[nodiscard]] virtual FRenderExtensionExpected
    Read ( const FRenderFramePassHandle InPass,
           const FRenderFrameResourceHandle InResource,
           const ERenderResourceState InState = ERenderResourceState::ShaderResource ) noexcept = 0;

    /** @brief Writes to a resource in a pass, as RenderTarget or DepthWrite. */
    [[nodiscard]] virtual FRenderExtensionExpected
    Write ( const FRenderFramePassHandle InPass,
            const FRenderFrameResourceHandle InResource,
            const ERenderResourceState InState = ERenderResourceState::RenderTarget ) noexcept = 0;

    /** @brief Compiles the frame builder into a compiled frame. */
    [[nodiscard]] virtual TUniquePtr<IRenderCompiledFrame> Compile () noexcept = 0;
};

} // namespace Lumen
