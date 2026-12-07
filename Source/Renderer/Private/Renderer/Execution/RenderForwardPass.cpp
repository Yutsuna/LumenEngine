/**
 * @file RenderForwardPass.cpp
 * @brief Implements the built-in forward pass.
 */

#include <Core/EnumFlags.hpp>
#include <Maths/Vec.hpp>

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

#include <Renderer/Execution/RenderExecutionError.hpp>
#include <Renderer/Execution/RenderForwardPass.hpp>
#include <Renderer/Execution/RendererAssets.hpp>

/**
 * Public
 */

Lumen::TExpected<Lumen::FRenderForwardPass, Lumen::ERendererError>
Lumen::FRenderForwardPass::Create ( RHI::IRHIDevice &InDevice, const FRenderShaderSet &InShaders ) noexcept
{
    if ( InShaders.InlineConstantBytes < 128U ) [[unlikely]]
    {
        return MakeUnexpected( ERendererError::InvalidDesc );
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

Lumen::TExpected<Lumen::UInt32, Lumen::ERendererError> Lumen::FRenderForwardPass::Record (
    RHI::IRHICommandList &InCommandList, const FRenderFrameInput &InFrame, const FRendererAssets &InAssets ) noexcept
{
    /**
     * INFO: Resolve the target barrier plan once, then emit begin, draws, and end in order.
     */

    LUMEN_EXPECT( Plan, BarrierCache.GetOrResolve( InFrame.Texture ) );
    LUMEN_TRY_EXPECT_ERROR( BeginPass( InCommandList, InFrame, *Plan ) );
    LUMEN_EXPECT( DrawCount, RecordVisibleProxies( InCommandList, InAssets ) );
    LUMEN_TRY_EXPECT_ERROR( EndPass( InCommandList, *Plan ) );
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

Lumen::TExpected<Lumen::TSharedRef<Lumen::RHI::IRHIShader>, Lumen::ERendererError>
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

    const auto Result = InDevice.CreateShader( Desc );
    if ( not Result ) [[unlikely]]
    {
        return RenderCreationFailed();
    }
    return *Result;
}

/* */

Lumen::TExpected<Lumen::TSharedRef<Lumen::RHI::IRHIPipelineLayout>, Lumen::ERendererError>
Lumen::FRenderForwardPass::CreatePipelineLayout ( RHI::IRHIDevice &InDevice, const UInt32 InInlineConstantBytes ) noexcept
{
    /**
     * INFO: Declare the single inline-constant range at offset zero for all graphics stages.
     */

    RHI::FRHIPipelineLayoutDesc LayoutDesc;
    LayoutDesc.InlineConstants.push_back(
        { .Offset = 0U, .Size = InInlineConstantBytes, .Stages = RHI::ERHIShaderStage::AllGraphics } );

    const auto LayoutResult = InDevice.CreatePipelineLayout( LayoutDesc );
    if ( not LayoutResult ) [[unlikely]]
    {
        return RenderCreationFailed();
    }
    return *LayoutResult;
}

/* */

Lumen::TExpected<Lumen::TSharedRef<Lumen::RHI::IRHIPipeline>, Lumen::ERendererError>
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
    PipelineDesc.VertexLayout.Buffers.push_back(
        { .Slot = 0U, .Stride = static_cast<UInt32>( sizeof( Maths::FVec3f ) ), .Rate = RHI::ERHIVertexInputRate::Vertex } );
    PipelineDesc.VertexLayout.Attributes.push_back(
        { .Location = 0U, .BufferSlot = 0U, .Format = RHI::ERHIFormat::RGB32Float, .Offset = 0U } );
    PipelineDesc.Topology = RHI::ERHIPrimitiveTopology::TriangleList;
    PipelineDesc.ColorFormats.push_back( RHI::ERHIFormat::RGBA8Unorm );

    const auto PipelineResult = InDevice.CreateGraphicsPipeline( PipelineDesc );
    if ( not PipelineResult ) [[unlikely]]
    {
        return RenderCreationFailed();
    }
    return *PipelineResult;
}

/* */

const Lumen::FRenderCameraRecord *Lumen::FRenderForwardPass::SelectActiveCamera ( const FRenderSnapshotView &InView ) noexcept
{
    const FRenderCameraRecord *Camera = nullptr;

    /**
     * INFO: Walk every camera in the snapshot.
     */

    for ( const FRenderCameraRecord &Candidate : InView.Cameras )
    {
        /**
         * INFO: Skip cameras that are not flagged active.
         */

        if ( not HasAnyFlags( Candidate.Flags, ERenderCameraFlags::Active ) )
        {
            continue;
        }

        /**
         * INFO: Keep the active camera with the smallest proxy id.
         */

        if ( Camera == nullptr or Candidate.ProxyId < Camera->ProxyId )
        {
            Camera = &Candidate;
        }
    }
    return Camera;
}

/* */

Lumen::Bool Lumen::FRenderForwardPass::WriteCameraInlineConstants ( const FRenderCameraRecord *InCamera,
                                                                    RHI::IRHICommandList &InCommandList ) noexcept
{
    namespace Maths = Lumen::Maths;
    static_assert( sizeof( Maths::FMat4x4f ) == 64U, "The forward pass inline-constant layout requires 64-byte matrices." );

    Lumen::TArray<Lumen::Byte, 128U> Constants{};

    /**
     * INFO: Fall back to identity matrices when no camera is active.
     */

    const Maths::FMat4x4f ViewMatrix = InCamera != nullptr ? InCamera->View : Maths::FMat4x4f::Identity();
    const Maths::FMat4x4f Projection = InCamera != nullptr ? InCamera->Projection : Maths::FMat4x4f::Identity();

    /**
     * INFO: Pack view then projection into the 128-byte inline-constant block.
     */

    std::memcpy( Constants.data(), &ViewMatrix, sizeof( ViewMatrix ) );
    std::memcpy( Constants.data() + sizeof( ViewMatrix ), &Projection, sizeof( Projection ) );

    return InCommandList.SetInlineConstants( RHI::ERHIShaderStage::AllGraphics, 0U, Constants ).HasValue();
}

/* */

Lumen::TExpected<void, Lumen::ERendererError> Lumen::FRenderForwardPass::BeginPass (
    RHI::IRHICommandList &InCommandList, const FRenderFrameInput &InFrame, const FRenderBarrierCache::FPlan &InPlan ) noexcept
{
    /**
     * INFO: Record the target barriers scheduled before the pass.
     */

    if ( not RecordBarriers( InPlan, ERenderTransitionRecordPoint::BeforePass, InCommandList ) ) [[unlikely]]
    {
        return RenderRHIError();
    }

    /**
     * INFO: Open the rendering scope, then bind the pipeline and camera constants inside it.
     */

    SetRenderingTarget( RenderingDesc, InFrame.View, InFrame.Extent, InFrame.Clear );
    const RHI::FRHIExpected Begin         = InCommandList.BeginRendering( RenderingDesc );
    const RHI::FRHIExpected PipelineBound = Begin ? InCommandList.SetPipeline( Pipeline ) : Begin;
    if ( not PipelineBound or not WriteCameraInlineConstants( SelectActiveCamera( InFrame.Snapshot ), InCommandList ) )
        [[unlikely]]
    {
        return RenderRHIError();
    }
    return {};
}

/* */

Lumen::TExpected<Lumen::UInt32, Lumen::ERendererError> Lumen::FRenderForwardPass::RecordVisibleProxies /**< NOLINT */
    ( RHI::IRHICommandList &InCommandList, const FRendererAssets &InAssets ) const noexcept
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
         * INFO: Bind the geometry buffers and issue an indexed draw for the asset.
         */

        const RHI::FRHIExpected BoundVertex = InCommandList.SetVertexBuffer( 0U, Asset->VertexBuffer, 0U );
        const RHI::FRHIExpected BoundIndex =
            BoundVertex ? InCommandList.SetIndexBuffer( Asset->IndexBuffer, 0U, Asset->IndexFormat ) : BoundVertex;
        const RHI::FRHIExpected Drawn =
            BoundIndex ? InCommandList.DrawIndexed( { .IndexCount = Asset->IndexCount } ) : BoundIndex;
        if ( not Drawn ) [[unlikely]]
        {
            return RenderRHIError();
        }
        ++DrawCount;
    }
    return DrawCount;
}

/* */

Lumen::TExpected<void, Lumen::ERendererError> Lumen::FRenderForwardPass::EndPass /**< NOLINT */
    ( RHI::IRHICommandList &InCommandList, const FRenderBarrierCache::FPlan &InPlan ) const noexcept
{
    /**
     * INFO: Close the rendering scope, then record the after-pass barriers.
     */

    if ( not InCommandList.EndRendering() or
         not RecordBarriers( InPlan, ERenderTransitionRecordPoint::AfterPass, InCommandList ) ) [[unlikely]]
    {
        return RenderRHIError();
    }
    return {};
}
