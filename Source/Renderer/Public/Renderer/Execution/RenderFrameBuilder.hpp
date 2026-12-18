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
    [[nodiscard]] virtual FRenderExtensionExpected Draw ( UInt32 InVertexCount ) noexcept                = 0;

    /** @brief Binds the single vertex buffer slot; the stride comes from the pipeline. */
    [[nodiscard]] virtual FRenderExtensionExpected SetVertexBuffer ( const FRenderBufferRef &InBuffer,
                                                                     USize InOffset ) noexcept = 0;

    /** @brief Binds a UInt32 index buffer. */
    [[nodiscard]] virtual FRenderExtensionExpected SetIndexBuffer ( const FRenderBufferRef &InBuffer,
                                                                    USize InOffset ) noexcept = 0;

    [[nodiscard]] virtual FRenderExtensionExpected SetScissor ( const FRenderRect2D &InRect ) noexcept = 0;

    [[nodiscard]] virtual FRenderExtensionExpected
    DrawIndexed ( UInt32 InIndexCount, UInt32 InFirstIndex, Int32 InVertexOffset ) noexcept = 0;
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
     * @details Post features use ERenderLoadOp::Load to draw over what earlier recording left in the target.
     */
    [[nodiscard]] virtual FRenderExtensionExpected RecordPassScope ( IRenderPassEncoder &InEncoder,
                                                                     UInt32 InPassOrdinal,
                                                                     const FRenderTextureViewRef &InTargetView,
                                                                     const FRenderExtent3D &InTargetExtent,
                                                                     ERenderLoadOp InLoadOp,
                                                                     const FRenderPassBody &InBody ) noexcept = 0;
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

    /** @brief Imports a texture; the private side reads its committed state itself. */
    [[nodiscard]] virtual TRenderExtensionExpected<FRenderFrameResourceHandle>
    Import ( const FRenderTextureRef &InTexture ) noexcept = 0;

    /** @brief Marks the imported target that ends in the presentable state. */
    [[nodiscard]] virtual FRenderExtensionExpected SetTarget ( const FRenderTextureRef &InTexture ) noexcept = 0;

    /** @brief Adds a pass to the frame builder. */
    [[nodiscard]] virtual TRenderExtensionExpected<FRenderFramePassHandle> AddPass ( Bool bHasSideEffects = false ) noexcept = 0;

    /** @brief Reads from a resource in a pass. */
    [[nodiscard]] virtual FRenderExtensionExpected Read ( const FRenderFramePassHandle InPass,
                                                          const FRenderFrameResourceHandle InResource ) noexcept = 0;

    /** @brief Writes to a resource in a pass. */
    [[nodiscard]] virtual FRenderExtensionExpected Write ( const FRenderFramePassHandle InPass,
                                                           const FRenderFrameResourceHandle InResource ) noexcept = 0;

    /** @brief Compiles the frame builder into a compiled frame. */
    [[nodiscard]] virtual TUniquePtr<IRenderCompiledFrame> Compile () noexcept = 0;
};

} // namespace Lumen
