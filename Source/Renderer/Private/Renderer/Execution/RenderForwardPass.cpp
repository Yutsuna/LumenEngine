/**
 * @file RenderForwardPass.cpp
 * @brief Implements the built-in forward pass.
 */

#include <Core/EnumFlags.hpp>
#include <Maths/Matrix.hpp>
#include <Maths/Vec.hpp>

#include <cstddef>

#include <String/StringUtils.hpp>

#include <RHI/Commands/IRHICommandList.hpp>
#include <RHI/Commands/RHIDrawArguments.hpp>
#include <RHI/Device/IRHIDevice.hpp>
#include <RHI/Pipelines/RHIGraphicsPipelineDesc.hpp>
#include <RHI/Pipelines/RHIPipelineLayoutDesc.hpp>
#include <RHI/Pipelines/RHIPrimitiveTopology.hpp>
#include <RHI/Pipelines/RHIVertexLayout.hpp>
#include <RHI/Shaders/RHIShaderDesc.hpp>
#include <RHI/Types/RHIShaderFormat.hpp>
#include <RHI/Types/RHIShaderStage.hpp>

#include <Renderer/Execution/RenderErrorConversion.hpp>
#include <Renderer/Execution/RenderForwardPass.hpp>
#include <Renderer/Execution/RendererAssets.hpp>
#include <Renderer/Frame/RenderAssetRegistry.hpp>

/**
 * Public
 */

Lumen::TExpected<Lumen::FRenderForwardPass, Lumen::FRendererError>
Lumen::FRenderForwardPass::Create ( RHI::IRHIDevice &InDevice, const FRenderShaderSet &InShaders ) noexcept
{
    if ( InShaders.InlineConstantBytes < FRenderShaderSet::ForwardPassInlineConstantBytes ) [[unlikely]]
    {
        FString Message = "Shader set must provide at least ";
        Message += ToString( static_cast<UInt64>( FRenderShaderSet::ForwardPassInlineConstantBytes ) );
        Message += " inline-constant bytes (view, projection and world).";
        return RendererFailure( ERendererError::InvalidDesc, std::move( Message ) );
    }

    const TSpan<const Byte> VertexBytecode = { InShaders.VertexBytecode.data(), InShaders.VertexBytecode.size() };
    const TSpan<const Byte> PixelBytecode  = { InShaders.PixelBytecode.data(), InShaders.PixelBytecode.size() };

    /**
     * INFO: Build both stages first; a failure here leaves no pipeline state behind.
     */

    LUMEN_EXPECT( VertexShader,
                  CreateShader( InDevice, RHI::ERHIShaderStage::Vertex, InShaders.VertexEntryPoint, VertexBytecode, InShaders ) );
    LUMEN_EXPECT( PixelShader,
                  CreateShader( InDevice, RHI::ERHIShaderStage::Pixel, InShaders.PixelEntryPoint, PixelBytecode, InShaders ) );

    /**
     * INFO: The layout exposes the single inline-constant range both stages share.
     */

    LUMEN_EXPECT( Layout, CreatePipelineLayout( InDevice, InShaders.InlineConstantBytes ) );

    /**
     * INFO: Assemble the fixed forward pipeline over the created layout.
     */

    LUMEN_EXPECT( CreatedPipeline, CreateGraphicsPipeline( InDevice, VertexShader, PixelShader, Layout ) );
    return FRenderForwardPass( CreatedPipeline );
}

/* */

Lumen::TExpected<Lumen::UInt32, Lumen::FRendererError> Lumen::FRenderForwardPass::Record (
    RHI::IRHICommandList &InCommandList, const FRenderFrameInput &InFrame, const FRendererAssets &InAssets ) noexcept
{
    /**
     * INFO: Resolve the target barrier plan once, then emit begin, draws, and end in order.
     *       A failure at any step abandons the partially recorded list inside its rendering
     *       scope: it is never submitted, and the next Begin() legally transitions
     *       Rendering->Recording and clears the stream, so the discard needs no EndPass here.
     */

    LUMEN_EXPECT( Plan, BarrierCache.GetOrResolve( InFrame.Texture ) );
    LUMEN_TRY( BeginPass( InCommandList, InFrame, *Plan ) );
    LUMEN_EXPECT( DrawCount, RecordVisibleProxies( InCommandList, InFrame, InAssets ) );
    LUMEN_TRY( EndPass( InCommandList, *Plan ) );
    return DrawCount;
}

/**
 * Private
 */

Lumen::FRenderForwardPass::FRenderForwardPass ( TSharedRef<RHI::IRHIPipeline> InPipeline ) noexcept
    : Pipeline( std::move( InPipeline ) )
{
    /* */
}

/* */

Lumen::RHI::ERHIShaderFormat Lumen::FRenderForwardPass::ToRHIShaderFormat ( const ERenderShaderFormat InFormat ) noexcept
{
    switch ( InFormat )
    {
    case ERenderShaderFormat::Source:
        return RHI::ERHIShaderFormat::Source;
    case ERenderShaderFormat::Bytecode:
        return RHI::ERHIShaderFormat::PortableBytecode;
    case ERenderShaderFormat::Null:
    default:
        return RHI::ERHIShaderFormat::Null;
    }
}

/* */

Lumen::TExpected<Lumen::TSharedRef<Lumen::RHI::IRHIShader>, Lumen::FRendererError>
Lumen::FRenderForwardPass::CreateShader ( RHI::IRHIDevice &InDevice,
                                          const RHI::ERHIShaderStage InStage,
                                          const FString &InEntryPoint,
                                          const TSpan<const Byte> InBytecode,
                                          const FRenderShaderSet &InShaders ) noexcept
{
    /**
     * INFO: Seed the reflection with the inline-constant size declared by the shader set.
     */

    RHI::FRHIShaderReflection Reflection = {};
    Reflection.InlineConstantBytes       = InShaders.InlineConstantBytes;

    RHI::FRHIShaderDesc Desc = {
        .Bytecode = InBytecode,

        .Stage      = InStage,
        .EntryPoint = InEntryPoint,
        .Format     = ToRHIShaderFormat( InShaders.Format ),
        .Reflection = std::move( Reflection ),
    };

    /**
     * INFO: Ask the device to create the stage shader from the assembled description.
     */

    LUMEN_EXPECT( Shader, InDevice.CreateShader( Desc ) );
    return Shader;
}

/* */

Lumen::TExpected<Lumen::TSharedRef<Lumen::RHI::IRHIPipelineLayout>, Lumen::FRendererError>
Lumen::FRenderForwardPass::CreatePipelineLayout ( RHI::IRHIDevice &InDevice, const UInt32 InInlineConstantBytes ) noexcept
{
    /**
     * INFO: Declare the single inline-constant range at offset zero for all graphics stages.
     */

    RHI::FRHIPipelineLayoutDesc LayoutDesc;
    LayoutDesc.InlineConstants.push_back(
        { .Offset = 0U, .Size = InInlineConstantBytes, .Stages = RHI::ERHIShaderStage::AllGraphics } );

    LUMEN_EXPECT( Layout, InDevice.CreatePipelineLayout( LayoutDesc ) );
    return Layout;
}

/* */

Lumen::TExpected<Lumen::TSharedRef<Lumen::RHI::IRHIPipeline>, Lumen::FRendererError>
Lumen::FRenderForwardPass::CreateGraphicsPipeline ( RHI::IRHIDevice &InDevice,
                                                    const TSharedRef<RHI::IRHIShader> &InVertexShader,
                                                    const TSharedRef<RHI::IRHIShader> &InPixelShader,
                                                    const TSharedRef<RHI::IRHIPipelineLayout> &InLayout ) noexcept
{
    /**
     * INFO: Describe the fixed forward pipeline: one vertex buffer, triangle list, one color format.
     */

    RHI::FRHIGraphicsPipelineDesc PipelineDesc;
    PipelineDesc.VertexShader = InVertexShader;
    PipelineDesc.PixelShader  = InPixelShader;
    PipelineDesc.Layout       = InLayout;
    PipelineDesc.VertexLayout.Buffers.push_back( { .Slot   = 0U,
                                                   .Stride = static_cast<UInt32>( sizeof( FRenderGeometryVertex ) ),
                                                   .Rate   = RHI::ERHIVertexInputRate::Vertex } );
    PipelineDesc.VertexLayout.Attributes.push_back(
        { .Location   = 0U,
          .BufferSlot = 0U,
          .Format     = RHI::ERHIFormat::RGB32Float,
          .Offset     = static_cast<UInt32>( offsetof( FRenderGeometryVertex, Position ) ) } );
    PipelineDesc.VertexLayout.Attributes.push_back(
        { .Location   = 1U,
          .BufferSlot = 0U,
          .Format     = RHI::ERHIFormat::RGB32Float,
          .Offset     = static_cast<UInt32>( offsetof( FRenderGeometryVertex, Color ) ) } );
    PipelineDesc.Topology = RHI::ERHIPrimitiveTopology::TriangleList;
    PipelineDesc.ColorFormats.push_back( RHI::ERHIFormat::RGBA8Unorm );

    LUMEN_EXPECT( CreatedPipeline, InDevice.CreateGraphicsPipeline( PipelineDesc ) );
    return CreatedPipeline;
}

/* */

Lumen::RHI::FRHIExpected Lumen::FRenderForwardPass::WriteCameraInlineConstants ( const FRenderCameraRecord *InCamera,
                                                                                 RHI::IRHICommandList &InCommandList ) noexcept
{
    namespace Maths = Lumen::Maths;

    /**
     * INFO: Fall back to identity matrices when no camera is active.
     */

    const Maths::FMat4x4f ViewMatrix = InCamera != nullptr ? InCamera->View : Maths::FMat4x4f::Identity();
    const Maths::FMat4x4f Projection = InCamera != nullptr ? InCamera->Projection : Maths::FMat4x4f::Identity();

    /**
     * INFO: Pack view then projection into the bytes preceding World; the layout offsets are
     *       pinned by FForwardInlineConstants, never restated as magic numbers here.
     */

    const FForwardInlineConstants Constants{ ViewMatrix, Projection, Maths::FMat4x4f::Identity() };
    const TSpan<const Byte> CameraBytes{ reinterpret_cast<const Byte *>( &Constants ),
                                         static_cast<USize>( offsetof( FForwardInlineConstants, World ) ) };
    return InCommandList.SetInlineConstants( RHI::ERHIShaderStage::AllGraphics, 0U, CameraBytes );
}

/* */

Lumen::RHI::FRHIExpected Lumen::FRenderForwardPass::WriteWorldInlineConstants ( const Maths::FMat4x4f &InWorld,
                                                                                RHI::IRHICommandList &InCommandList ) noexcept
{
    /**
     * INFO: The world slot follows the camera pair, so the per-proxy write touches only its own
     *       64 bytes and leaves the pass-level view/projection untouched.
     */

    return InCommandList.SetInlineConstants( RHI::ERHIShaderStage::AllGraphics,
                                             static_cast<UInt32>( offsetof( FForwardInlineConstants, World ) ),
                                             Maths::AsBytes( InWorld ) );
}

/* */

Lumen::TExpected<void, Lumen::FRendererError> Lumen::FRenderForwardPass::BeginPass (
    RHI::IRHICommandList &InCommandList, const FRenderFrameInput &InFrame, const FRenderBarrierCache::FPlan &InPlan ) noexcept
{
    /**
     * INFO: Record the target barriers scheduled before the pass.
     */

    LUMEN_TRY( RecordBarriers( InPlan, ERenderTransitionRecordPoint::BeforePass, InCommandList ) );

    /**
     * INFO: Open the rendering scope, then bind the pipeline and camera constants inside it.
     */

    SetRenderingTarget( RenderingDesc, InFrame.View, InFrame.Extent, InFrame.Clear );
    LUMEN_TRY( InCommandList.BeginRendering( RenderingDesc ) );
    LUMEN_TRY( InCommandList.SetPipeline( Pipeline ) );
    LUMEN_TRY( WriteCameraInlineConstants( InFrame.Snapshot.FindActiveCamera(), InCommandList ) );
    return {};
}

/* */

Lumen::TExpected<Lumen::UInt32, Lumen::FRendererError> Lumen::FRenderForwardPass::RecordVisibleProxies /**< NOLINT */
    ( RHI::IRHICommandList &InCommandList, const FRenderFrameInput &InFrame, const FRendererAssets &InAssets ) const noexcept
{
    /**
     * INFO: Draw only visible proxies backed by a registered geometry asset.
     */

    UInt32 DrawCount = 0U;

    for ( const FRenderProxyEntry &Proxy : InAssets.GetEntries() )
    {
        /**
         * INFO: Skip proxies that are not visible.
         */

        if ( not HasAnyFlags( Proxy.Flags, ERenderMeshFlags::Visible ) )
        {
            continue;
        }

        /**
         * INFO: Skip proxies that are not backed by a registered geometry asset.
         */

        const FRenderGeometryAsset *Asset = InAssets.FindAsset( Proxy.MeshAssetId );
        if ( Asset == nullptr )
        {
            continue;
        }

        /**
         * INFO: The synced proxy index addresses this frame's snapshot; a missing transform is
         *       an internal inconsistency, reported instead of drawing at the origin.
         */

        const TOptional<FRenderTransformRecord> Transform = InFrame.Snapshot.GetTransform( Proxy.TransformIndex );
        if ( not Transform or Transform->ProxyId != Proxy.ProxyId ) [[unlikely]]
        {
            return RendererFailure( ERendererError::GraphFailed, "A visible proxy has no transform in the current snapshot." );
        }
        LUMEN_TRY( WriteWorldInlineConstants( Transform->WorldTransform, InCommandList ) );

        /**
         * INFO: Bind the geometry buffers and issue an indexed draw for the asset.
         */

        LUMEN_TRY( InCommandList.SetVertexBuffer( 0U, Asset->VertexBuffer, 0U ) );
        LUMEN_TRY( InCommandList.SetIndexBuffer( Asset->IndexBuffer, 0U, Asset->IndexFormat ) );
        LUMEN_TRY( InCommandList.DrawIndexed( { .IndexCount = Asset->IndexCount } ) );
        ++DrawCount;
    }
    return DrawCount;
}

/* */

Lumen::TExpected<void, Lumen::FRendererError> Lumen::FRenderForwardPass::EndPass /**< NOLINT */
    ( RHI::IRHICommandList &InCommandList, const FRenderBarrierCache::FPlan &InPlan ) const noexcept
{
    /**
     * INFO: Close the rendering scope, then record the after-pass barriers.
     */

    LUMEN_TRY( InCommandList.EndRendering() );
    LUMEN_TRY( RecordBarriers( InPlan, ERenderTransitionRecordPoint::AfterPass, InCommandList ) );
    return {};
}
