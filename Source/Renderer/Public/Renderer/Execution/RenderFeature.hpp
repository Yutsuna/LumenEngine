/**
 * @file RenderFeature.hpp
 * @brief Backend-neutral resource factories and frame-extension contract.
 */

#pragma once

#include <RendererExport.hpp>

#include <Core/CoreTypes.hpp>
#include <Core/EnumFlags.hpp>

#include <Renderer/Execution/RendererError.hpp>

#include <Renderer/Execution/RenderFrameTypes.hpp>
#include <Renderer/Execution/RenderPipelineState.hpp>
#include <Renderer/Frame/RenderFrameContracts.hpp>
#include <Rendering/RenderSnapshotView.hpp>

#include <Memory/SharedPtr.hpp>
#include <Memory/Span.hpp>
#include <Memory/UniquePtr.hpp>
#include <Templates/Optional.hpp>
#include <Templates/Vector.hpp>

namespace Lumen
{

class IRenderPassEncoder;
class IRenderFrameBuilder;
struct FRenderFrameCapacities;

/**
 * @enum ERenderShaderStage
 * @brief Shader stages exposed to features.
 */
enum class ERenderShaderStage : UInt8
{
    Vertex,
    Pixel,
    AllGraphics,
    Compute,
};

/**
 * @enum ERenderShaderBindingKind
 * @brief Kinds of inline shader binding.
 */
enum class ERenderShaderBindingKind : UInt8
{
    ConstantBuffer,
};

/**
 * @enum ERenderFilter
 * @brief Texture filtering modes.
 */
enum class ERenderFilter : UInt8
{
    Nearest,
    Linear,
};

/**
 * @enum ERenderAddressMode
 * @brief What a sampler reads outside [0, 1].
 */
enum class ERenderAddressMode : UInt8
{
    Repeat,
    MirroredRepeat,
    ClampToEdge,
    ClampToBorder, /**< Zero in every channel. */
};

/**
 * @enum ERenderBindingType
 * @brief Binding types exposed to features.
 */
enum class ERenderBindingType : UInt8
{
    CombinedTextureSampler,
};

/**
 * @enum ERenderResourceState
 * @brief Declarative states used by frame-graph access declarations.
 * @details Barrier bookkeeping is performed by Renderer/Private; features only declare intent. A pass reads a texture as
 *          ShaderResource or DepthRead, and writes it as RenderTarget or DepthWrite.
 */
enum class ERenderResourceState : UInt8
{
    Undefined,
    Common,
    ShaderResource,
    RenderTarget,
    DepthWrite, /**< Depth attachment, tested and written. */
    DepthRead,  /**< Depth attachment, tested only. */
    Present,
};

/**
 * @enum ERenderQueueType
 * @brief Queue kinds exposed to features.
 */
enum class ERenderQueueType : UInt8
{
    Graphics,
};

/**
 * @enum ERenderLoadOp
 * @brief Load operations exposed to the pass encoder.
 */
enum class ERenderLoadOp : UInt8
{
    DontCare,
    Clear,
    Load,
};

/**
 * @enum ERenderStoreOp
 * @brief Store operations exposed to the pass encoder.
 */
enum class ERenderStoreOp : UInt8
{
    Store,
    DontCare, /**< Nothing reads the attachment after the pass. */
};

/**
 * @enum ERenderBufferUsage
 * @brief Roles a feature buffer may play (bitmask).
 */
enum class ERenderBufferUsage : UInt8
{
    None   = 0U,
    Vertex = 1U << 0U,
    Index  = 1U << 1U,
};

LUMEN_ENUM_FLAGS( ERenderBufferUsage )

/**
 * @struct FRenderRect2D
 * @brief Signed top-left-origin rectangle used for scissors.
 */
struct FRenderRect2D final
{
    Int32 X       = 0;
    Int32 Y       = 0;
    UInt32 Width  = 0U;
    UInt32 Height = 0U;

    /** @brief Whether the rectangle encloses at least one pixel. */
    [[nodiscard]] constexpr Bool IsValid () const noexcept;

    /** @brief Whether both rectangles cover the exact same bounds. */
    [[nodiscard]] constexpr Bool operator==( const FRenderRect2D &InOther ) const noexcept = default;

    /** @brief Whether the rectangles cover different bounds. */
    [[nodiscard]] constexpr Bool operator!=( const FRenderRect2D &InOther ) const noexcept = default;

    /**
     * @brief The intersection of this rectangle and InOther, or a zero-sized rectangle at the intersection origin
     *        when disjoint.
     * @details Edges are computed in 64-bit, so extreme-but-typable rectangles cannot overflow.
     */
    [[nodiscard]] constexpr FRenderRect2D Intersect ( const FRenderRect2D &InOther ) const noexcept;
};

/**
 * @class IRenderOpaqueObject
 * @brief Common base for all opaque renderer resources handed to features.
 */
class IRenderOpaqueObject
{
public:

    virtual ~IRenderOpaqueObject () noexcept = default;
};

using FRenderTextureRef        = TSharedPtr<IRenderOpaqueObject>;
using FRenderTextureViewRef    = TSharedPtr<IRenderOpaqueObject>;
using FRenderBufferRef         = TSharedPtr<IRenderOpaqueObject>;
using FRenderSamplerRef        = TSharedPtr<IRenderOpaqueObject>;
using FRenderShaderRef         = TSharedPtr<IRenderOpaqueObject>;
using FRenderPipelineRef       = TSharedPtr<IRenderOpaqueObject>;
using FRenderPipelineLayoutRef = TSharedPtr<IRenderOpaqueObject>;
using FRenderBindingLayoutRef  = TSharedPtr<IRenderOpaqueObject>;
using FRenderBindingSetRef     = TSharedPtr<IRenderOpaqueObject>;

/**
 * @struct FRenderBufferDesc
 * @brief Neutral buffer creation inputs; buffers are CPU-writable and rewritten by their feature during Record.
 */
struct FRenderBufferDesc final
{
    USize Size               = 0ULL;
    ERenderBufferUsage Usage = ERenderBufferUsage::Vertex;
};

/**
 * @struct FRenderVertexAttribute
 * @brief One vertex attribute, read from the vertex buffer bound for its rate.
 */
struct FRenderVertexAttribute final
{
    UInt32 Location             = 0U;
    ERenderFormat Format        = ERenderFormat::Unknown;
    UInt32 Offset               = 0U; /**< Bytes from the start of the vertex, or of the instance. */
    ERenderVertexInputRate Rate = ERenderVertexInputRate::Vertex;
};

/**
 * @struct FRenderShaderDesc
 * @brief Neutral shader creation inputs.
 */
struct FRenderShaderDesc final
{
    ERenderShaderStage Stage   = ERenderShaderStage::Pixel;
    ERenderShaderFormat Format = ERenderShaderFormat::Source;
    FString EntryPoint         = "main";
    TSpan<const Byte> Bytecode;
    USize InlineConstantBytes            = 0ULL;
    ERenderShaderBindingKind BindingKind = ERenderShaderBindingKind::ConstantBuffer;
};

/**
 * @struct FRenderSamplerDesc
 * @brief Neutral sampler creation inputs.
 */
struct FRenderSamplerDesc final
{
    ERenderFilter MinFilter     = ERenderFilter::Linear;
    ERenderFilter MagFilter     = ERenderFilter::Linear;
    ERenderFilter MipFilter     = ERenderFilter::Linear;
    ERenderAddressMode AddressU = ERenderAddressMode::ClampToEdge;
    ERenderAddressMode AddressV = ERenderAddressMode::ClampToEdge;
    ERenderAddressMode AddressW = ERenderAddressMode::ClampToEdge;

    /** @brief Makes the sampler compare the reference given by the shader with a depth texture, for shadow samplers. */
    TOptional<ERenderCompareFunction> Compare{};
};

/**
 * @struct FRenderBindingLayoutDesc
 * @brief Neutral binding layout creation inputs.
 */
struct FRenderBindingLayoutDesc final
{
    struct FEntry final
    {
        UInt32 Slot               = 0U;
        ERenderBindingType Type   = ERenderBindingType::CombinedTextureSampler;
        ERenderShaderStage Stages = ERenderShaderStage::Pixel;
    };

    TVector<FEntry> Entries;
};

/**
 * @struct FRenderPipelineLayoutDesc
 * @brief Neutral pipeline layout creation inputs.
 */
struct FRenderPipelineLayoutDesc final
{
    struct FRange final
    {
        UInt32 Offset             = 0U;
        UInt32 Size               = 0U;
        ERenderShaderStage Stages = ERenderShaderStage::AllGraphics;
    };

    TVector<FRenderBindingLayoutRef> BindingLayouts;
    TVector<FRange> InlineConstants;
};

/**
 * @struct FRenderGraphicsPipelineDesc
 * @brief Neutral graphics pipeline creation inputs.
 * @details The defaults draw filled triangles from both sides, without depth, over what the target holds.
 */
struct FRenderGraphicsPipelineDesc final
{
    FRenderShaderRef VertexShader;
    FRenderShaderRef PixelShader;
    FRenderPipelineLayoutRef Layout;
    ERenderPrimitiveTopology Topology = ERenderPrimitiveTopology::TriangleList;
    TVector<ERenderFormat> ColorFormats;

    /** INFO: Empty means vertex pulling / fullscreen draws without a vertex buffer. */
    TVector<FRenderVertexAttribute> VertexAttributes;

    UInt32 VertexStride   = 0U; /**< Bytes from one vertex to the next; required by the attributes of that rate. */
    UInt32 InstanceStride = 0U; /**< Same, from one instance to the next. */

    FRenderRasterizerState Rasterizer{};
    FRenderDepthState Depth{};
    FRenderBlendState Blend{}; /**< Applies to every color format. */

    /** INFO: When true the pipeline expects IRenderPassEncoder::SetScissor before drawing. */
    Bool bDynamicScissor = false;
};

/**
 * @struct FRenderTextureDesc
 * @brief Neutral texture creation inputs; usage and initial state are backend decisions.
 * @details Every texture can be drawn to and sampled. A depth format makes a depth attachment, which WriteTexture refuses.
 */
struct FRenderTextureDesc final
{
    FRenderExtent3D Extent{ 1U, 1U, 1U };
    ERenderFormat Format = ERenderFormat::RGBA8Unorm;
};

/**
 * @struct FRenderBindingWrite
 * @brief One combined texture/sampler binding write.
 */
struct FRenderBindingWrite final
{
    UInt32 Slot = 0U;
    FRenderTextureViewRef View;
    FRenderSamplerRef Sampler;
};

/**
 * @struct FRenderHostCapabilities
 * @brief Neutral capabilities exposed to features.
 */
struct FRenderHostCapabilities final
{
    /** INFO: True on a software adapter (Mesa llvmpipe in headless CI); features may halve their resolution. */
    Bool bSoftwareAdapter = false;
    FString DeviceName;
};

/**
 * @class IRenderFeatureHost
 * @brief Neutral resource factories implemented by Renderer/Private over the private RHI device.
 */
class RENDERER_EXPORT IRenderFeatureHost
{
public:

    virtual ~IRenderFeatureHost () noexcept = default;

    [[nodiscard]] virtual const FRenderHostCapabilities &GetCapabilities () const noexcept = 0;

    [[nodiscard]] virtual TRenderExtensionExpected<FRenderShaderRef>
    CreateShader ( const FRenderShaderDesc &InDesc ) noexcept = 0;
    [[nodiscard]] virtual TRenderExtensionExpected<FRenderSamplerRef>
    CreateSampler ( const FRenderSamplerDesc &InDesc ) noexcept = 0;
    [[nodiscard]] virtual TRenderExtensionExpected<FRenderBindingLayoutRef>
    CreateBindingLayout ( const FRenderBindingLayoutDesc &InDesc ) noexcept = 0;
    [[nodiscard]] virtual TRenderExtensionExpected<FRenderPipelineLayoutRef>
    CreatePipelineLayout ( const FRenderPipelineLayoutDesc &InDesc ) noexcept = 0;
    [[nodiscard]] virtual TRenderExtensionExpected<FRenderPipelineRef>
    CreateGraphicsPipeline ( const FRenderGraphicsPipelineDesc &InDesc ) noexcept = 0;
    [[nodiscard]] virtual TRenderExtensionExpected<FRenderTextureRef>
    CreateTexture ( const FRenderTextureDesc &InDesc ) noexcept = 0;
    [[nodiscard]] virtual TRenderExtensionExpected<FRenderBufferRef>
    CreateBuffer ( const FRenderBufferDesc &InDesc ) noexcept = 0;

    /**
     * @brief Copies bytes into a dynamic buffer; valid during Initialize and Record, when the previous frame
     *        has completed on the GPU.
     */
    [[nodiscard]] virtual FRenderExtensionExpected
    WriteBuffer ( const FRenderBufferRef &InBuffer, USize InOffset, TSpan<const Byte> InBytes ) noexcept = 0;

    /** @brief Uploads tightly packed texels of the texture's format to mip 0 and returns once they are visible. */
    [[nodiscard]] virtual FRenderExtensionExpected WriteTexture ( const FRenderTextureRef &InTexture,
                                                                  TSpan<const Byte> InTexels ) noexcept = 0;

    [[nodiscard]] virtual TRenderExtensionExpected<FRenderTextureViewRef>
    CreateTextureView ( const FRenderTextureRef &InTexture ) noexcept = 0;
    [[nodiscard]] virtual TRenderExtensionExpected<FRenderBindingSetRef>
    CreateBindingSet ( const FRenderBindingLayoutRef &InLayout ) noexcept                                                 = 0;
    [[nodiscard]] virtual FRenderExtensionExpected WriteBindingSet ( const FRenderBindingSetRef &InSet,
                                                                     TSpan<const FRenderBindingWrite> InWrites ) noexcept = 0;

    /** @brief Creates a declarative frame builder; its definition lives in RenderFrameBuilder.hpp. */
    [[nodiscard]] virtual TUniquePtr<IRenderFrameBuilder>
    CreateFrameBuilder ( const FRenderFrameCapacities &InCapacities ) noexcept = 0;
};

/**
 * @struct FRenderFrameExtensionContext
 * @brief Borrowed render-thread inputs valid only for the current record call.
 */
struct FRenderFrameExtensionContext final
{
    const FRenderSnapshotView &Snapshot;
    IRenderFeatureHost &Host;
    IRenderPassEncoder &Encoder;
    FRenderTextureRef TargetTexture;
    FRenderTextureViewRef TargetView;
    FRenderExtent3D Extent;
    FRenderFrameStatus &Status;
};

/**
 * @class IRenderFeature
 * @brief Backend-neutral replacement for the former RHI-exposing frame extension.
 */
class RENDERER_EXPORT IRenderFeature
{
public:

    virtual ~IRenderFeature () noexcept = default;

    [[nodiscard]] virtual FRenderExtensionExpected Initialize ( IRenderFeatureHost &InHost,
                                                                const FRenderExtent3D &InExtent ) noexcept = 0;

    /**
     * @brief Extent change hook; the default ignores the new extent.
     * @details Features owning extent-sized resources must override this hook; the default
     *          exists for features whose recorded work is extent-independent.
     */
    [[nodiscard]] virtual FRenderExtensionExpected Resize ( const FRenderExtent3D &InExtent ) noexcept;

    [[nodiscard]] virtual FRenderExtensionExpected Record ( const FRenderFrameExtensionContext &InContext ) noexcept = 0;

    /** @brief Post-submission hook; the default leaves the frame status untouched. */
    virtual void Commit ( UInt64 InTimelineValue, FRenderFrameStatus &InOutStatus ) noexcept;
};

/**
 * @struct FRenderPostFeature
 * @brief A feature recorded after the frame's main content, ordered by Order (ties keep insertion order).
 * @details Post features draw over the finished target (ERenderLoadOp::Load) and never replace the default
 *          rendering: they are unaffected by the technique and run after the path tracing resolve, so
 *          anything they draw stays out of any accumulation history.
 */
struct FRenderPostFeature final
{
    FString Name;
    Int32 Order = 0;
    TSharedPtr<IRenderFeature> Feature;
};

} // namespace Lumen

#include "Inline/RenderFeature.inl"
