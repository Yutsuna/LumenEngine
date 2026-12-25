/**
 * @file RenderForwardPass.cpp
 * @brief Implements the built-in forward pass.
 */

#include <Core/EnumFlags.hpp>
#include <Maths/Matrix.hpp>
#include <Maths/Vec.hpp>

#include <String/StringUtils.hpp>

#include <RHI/Commands/IRHICommandList.hpp>
#include <RHI/Commands/RHIDrawArguments.hpp>
#include <RHI/Device/IRHIDevice.hpp>
#include <RHI/Pipelines/RHIGraphicsPipelineDesc.hpp>
#include <RHI/Pipelines/RHIPipelineLayoutDesc.hpp>
#include <RHI/Pipelines/RHIPrimitiveTopology.hpp>
#include <RHI/Pipelines/RHIVertexLayout.hpp>
#include <RHI/Types/RHIShaderStage.hpp>

#include <Logging/Logger.hpp>

#include <Renderer/Backend/RenderRHIConversion.hpp>
#include <Renderer/Execution/RenderErrorConversion.hpp>
#include <Renderer/Execution/RenderForwardPass.hpp>
#include <Renderer/Execution/RendererAssets.hpp>
#include <Renderer/Frame/RenderAssetRegistry.hpp>
#include <Renderer/Frame/RenderSceneDepth.hpp>
#include <Renderer/Lighting/CameraParams.hpp>

/**
 * Private
 */

namespace
{

LUMEN_LOG_DEFINE_CATEGORY( LogRenderForwardPass, "RenderForwardPass" );

} // namespace

/**
 * Public
 */

Lumen::TExpected<Lumen::FRenderForwardPass, Lumen::FRendererError>
Lumen::FRenderForwardPass::Create ( RHI::IRHIDevice &InDevice, const FRenderShaderSet &InShaders ) noexcept
{
    /**
     * INFO: The session set becomes the pinned default cache entry, built eagerly so an
     *       invalid default still fails creation here; material entries build lazily.
     */

    const TSharedPtr<const FRenderShaderSet> DefaultShaderSet = MakeShared<const FRenderShaderSet>( InShaders );
    FRenderForwardPass Pass( DefaultShaderSet );
    LUMEN_TRY( Pass.GetOrCreatePipeline( InDevice, DefaultShaderSet, ERenderCullMode::Back, false, true ) );
    return Pass;
}

/* */

Lumen::TExpected<Lumen::UInt32, Lumen::FRendererError>
Lumen::FRenderForwardPass::Record ( RHI::IRHICommandList &InCommandList,
                                    RHI::IRHIDevice &InDevice,
                                    const FRenderFrameInput &InFrame,
                                    const FRendererAssets &InAssets,
                                    const TSharedPtr<RHI::IRHITextureView> &InSceneDepth ) noexcept
{
    /**
     * INFO: Resolve the target barrier plan once, then emit begin, draws, and end in order.
     *       A failure at any step abandons the partially recorded list inside its rendering
     *       scope: it is never submitted, and the next Begin() legally transitions
     *       Rendering->Recording and clears the stream, so the discard needs no EndPass here.
     */

    LUMEN_EXPECT( Plan, BarrierCache.GetOrResolve( InFrame.Texture ) );
    LUMEN_TRY( BeginPass( InCommandList, InFrame, *Plan, InSceneDepth ) );
    LUMEN_EXPECT( DrawCount, RecordVisibleProxies( InCommandList, InDevice, InFrame, InAssets, InSceneDepth.IsValid() ) );
    LUMEN_TRY( EndPass( InCommandList, *Plan ) );
    return DrawCount;
}

/* */

Lumen::USize Lumen::FRenderForwardPass::GetPipelineCacheSize () const noexcept
{
    return PipelineCache.size();
}

/* */

void Lumen::FRenderForwardPass::EvictUnused ( const FRendererAssets &InAssets ) noexcept
{
    /**
     * INFO: A non-pinned entry lives exactly while at least one registered material references
     *       its (set, culling) key. Counts are recomputed from the live materials on every
     *       eviction, so the two owners (material registry here, pipeline cache in this pass)
     *       can never disagree through a stale counter.
     */

    for ( ISize Index = static_cast<ISize>( PipelineCache.size() ) - 1; Index >= 0; --Index )
    {
        const FForwardPipelineEntry &Entry = PipelineCache[static_cast<USize>( Index )];
        if ( Entry.bPinned )
        {
            continue;
        }

        Bool bLive = false;
        for ( const FRenderMaterialAssetDesc &Material : InAssets.GetMaterials() )
        {
            if ( Material.Shaders.Get() == Entry.Key.ShaderSet and Material.Cull == Entry.Key.Cull )
            {
                bLive = true;
                break;
            }
        }
        if ( not bLive )
        {
            PipelineCache.erase( PipelineCache.begin() + Index );
        }
    }
}

/**
 * Private
 */

Lumen::FRenderForwardPass::FRenderForwardPass ( TSharedPtr<const FRenderShaderSet> InDefaultShaderSet ) noexcept
    : DefaultShaderSet( std::move( InDefaultShaderSet ) )
{
    /* */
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
                                                    const FRenderShaderSet &InShaders,
                                                    const ERenderCullMode InCull,
                                                    const Bool bInSceneDepth ) noexcept
{
    /**
     * INFO: Describe the fixed forward pipeline: one vertex buffer, triangle list, one color
     *       format, authored culling, and an explicit counter-clockwise front face.
     */

    LUMEN_EXPECT( Stages, CreateRHIGraphicsStages( InDevice, InShaders ) );
    LUMEN_EXPECT( Layout, CreatePipelineLayout( InDevice, InShaders.InlineConstantBytes ) );

    constexpr ERenderGeometryAttribute VertexInput[] = { ERenderGeometryAttribute::Position, ERenderGeometryAttribute::Color };

    RHI::FRHIGraphicsPipelineDesc PipelineDesc;
    PipelineDesc.VertexShader         = std::move( Stages.Vertex );
    PipelineDesc.PixelShader          = std::move( Stages.Pixel );
    PipelineDesc.Layout               = std::move( Layout );
    PipelineDesc.VertexLayout         = MakeGeometryVertexLayout( VertexInput );
    PipelineDesc.Topology             = RHI::ERHIPrimitiveTopology::TriangleList;
    PipelineDesc.Rasterizer.FrontFace = RHI::ERHIFrontFace::CounterClockwise;
    LUMEN_EXPECT_INTO( PipelineDesc.Rasterizer.Cull, ToRHI( InCull ) );
    PipelineDesc.ColorFormats.push_back( RHI::ERHIFormat::RGBA8Unorm );
    if ( bInSceneDepth )
    {
        LUMEN_EXPECT_INTO( PipelineDesc.DepthStencil, ToRHI( SceneDepthState ) );
        LUMEN_EXPECT_INTO( PipelineDesc.DepthStencilFormat, ToRHI( SceneDepthState.Format ) );
    }

    LUMEN_EXPECT( CreatedPipeline, InDevice.CreateGraphicsPipeline( PipelineDesc ) );
    return CreatedPipeline;
}

/* */

Lumen::TExpected<Lumen::TSharedRef<Lumen::RHI::IRHIPipeline>, Lumen::FRendererError>
Lumen::FRenderForwardPass::GetOrCreatePipeline ( RHI::IRHIDevice &InDevice,
                                                 const TSharedPtr<const FRenderShaderSet> &InShaderSet,
                                                 const ERenderCullMode InCull,
                                                 const Bool bSceneDepth,
                                                 const Bool bPinned ) noexcept
{
    /**
     * INFO: Cache hit by (set identity, culling). A pipeline retains its stages and its layout; the entry retains the
     *       shader set, whose identity is the key.
     */

    const FForwardPipelineKey Key{ .ShaderSet = InShaderSet.Get(), .Cull = InCull, .bSceneDepth = bSceneDepth };
    for ( FForwardPipelineEntry &Entry : PipelineCache )
    {
        if ( Entry.Key == Key )
        {
            if ( bPinned )
            {
                Entry.bPinned = true;
            }
            return Entry.Pipeline;
        }
    }

    if ( InShaderSet->InlineConstantBytes < FRenderShaderSet::ForwardPassInlineConstantBytes ) [[unlikely]]
    {
        FString Message = "Shader set must provide at least ";
        Message += ToString( static_cast<UInt64>( FRenderShaderSet::ForwardPassInlineConstantBytes ) );
        Message += " inline-constant bytes (view, projection and world).";
        return RendererFailure( ERendererError::InvalidDesc, std::move( Message ) );
    }

    LUMEN_EXPECT( CreatedPipeline, CreateGraphicsPipeline( InDevice, *InShaderSet, InCull, bSceneDepth ) );
    PipelineCache.push_back(
        FForwardPipelineEntry{ .Key = Key, .ShaderSet = InShaderSet, .bPinned = bPinned, .Pipeline = CreatedPipeline } );
    return CreatedPipeline;
}

/* */

Lumen::RHI::FRHIExpected Lumen::FRenderForwardPass::WriteCameraInlineConstants ( const FRenderCameraRecord &InCamera,
                                                                                 RHI::IRHICommandList &InCommandList ) noexcept
{
    /**
     * INFO: The shaders receive the device projection: applied as is, the one of a camera would lose the near half of its
     *       clip space. View and projection fill the bytes that precede World; the layout offsets are pinned by
     *       FForwardInlineConstants, never restated as magic numbers here.
     */

    const FForwardInlineConstants Constants{ InCamera.View, ToDeviceProjection( InCamera.Projection ),
                                             Maths::FMat4x4f::Identity() };
    return InCommandList.SetInlineConstants( RHI::ERHIShaderStage::AllGraphics, 0U,
                                             AsBytes( &Constants, 1ULL ).first( offsetof( FForwardInlineConstants, World ) ) );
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

Lumen::TExpected<void, Lumen::FRendererError>
Lumen::FRenderForwardPass::BeginPass ( RHI::IRHICommandList &InCommandList,
                                       const FRenderFrameInput &InFrame,
                                       const FRenderBarrierCache::FPlan &InPlan,
                                       const TSharedPtr<RHI::IRHITextureView> &InSceneDepth ) noexcept
{
    /**
     * INFO: Record the target barriers scheduled before the pass.
     */

    LUMEN_TRY( RecordBarriers( InPlan, ERenderTransitionRecordPoint::BeforePass, InCommandList ) );

    /**
     * INFO: Open the rendering scope only. Pipelines bind lazily per material group in
     *       RecordVisibleProxies, and the camera constants are (re)written right after each
     *       bind: inline constants are consumed by the bound program, so a second material's
     *       pipeline must receive its own copy before its first draw.
     */

    SetRenderingTarget( RenderingDesc, InFrame.View, InFrame.Extent, InFrame.Clear );
    RenderingDesc.DepthStencilAttachment = {};
    if ( InSceneDepth.IsValid() )
    {
        RenderingDesc.ColorAttachments.front().LoadOp   = RHI::ERHIRenderingLoadOp::Load;
        RenderingDesc.DepthStencilAttachment.View       = InSceneDepth;
        RenderingDesc.DepthStencilAttachment.ClearValue = RHI::FRHIDepthStencilClearValue{ .Depth = SceneDepthClear };
    }
    LUMEN_TRY( InCommandList.BeginRendering( RenderingDesc ) );
    return {};
}

/* */

Lumen::TExpected<Lumen::UInt32, Lumen::FRendererError> Lumen::FRenderForwardPass::RecordVisibleProxies /**< NOLINT */
    ( RHI::IRHICommandList &InCommandList,
      RHI::IRHIDevice &InDevice,
      const FRenderFrameInput &InFrame,
      const FRendererAssets &InAssets,
      const Bool bInSceneDepth ) noexcept
{
    /**
     * INFO: Draw visible proxies, resolving geometry and material separately. A missing
     *       geometry skips the draw with a log-once diagnostic (never silently, never per
     *       frame); a missing material falls back to the pinned session default the same
     *       way. The pipeline binds only when the (set, culling) key changes.
     */

    UInt32 DrawCount                       = 0U;
    const RHI::IRHIPipeline *BoundPipeline = nullptr;
    const FRenderCameraRecord Camera       = Lighting::ResolveCamera( InFrame.Snapshot );

    for ( const FRenderProxyEntry &Proxy : InAssets.GetEntries() )
    {
        LUMEN_EXPECT( Transform, ResolveVisibleTransform( InFrame.Snapshot, Proxy ) );
        if ( not Transform )
        {
            continue;
        }

        /**
         * INFO: Over a drawn scene only the materials that bring shaders are left to draw.
         */

        const FRenderMaterialAssetDesc *Material = InAssets.FindMaterial( Proxy.MaterialId );
        if ( bInSceneDepth and ( Material == nullptr or not Material->Shaders.IsValid() ) )
        {
            continue;
        }

        const FRenderGeometryAsset *const Asset = DrawnGeometry.Find( InAssets, Proxy );
        if ( Asset == nullptr ) [[unlikely]]
        {
            continue;
        }

        /**
         * INFO: A surface material carries data, not shaders. Without raster programs it uses the
         *       pinned session-default pipeline, with no BaseColor tint and no authored culling.
         *       Without this branch the null shader set would be dereferenced by GetOrCreatePipeline. That key,
         *       (default set, Back), is a guaranteed cache hit: no pipeline is created for a surface.
         */

        const Bool bSurfaceMaterial = Material != nullptr and not Material->Shaders.IsValid();
        TSharedPtr<const FRenderShaderSet> ShaderSet;
        ERenderCullMode Cull = ERenderCullMode::Back;
        if ( Material != nullptr and not bSurfaceMaterial )
        {
            ShaderSet = Material->Shaders;
            Cull      = Material->Cull;
            if ( LastFallbackMaterial and *LastFallbackMaterial == Proxy.MaterialId )
            {
                LastFallbackMaterial.Reset();
            }
        }
        else if ( DefaultShaderSet.IsValid() )
        {
            ShaderSet = DefaultShaderSet;
            Cull      = ERenderCullMode::Back;
            if ( not LastFallbackMaterial or *LastFallbackMaterial != Proxy.MaterialId )
            {
                LastFallbackMaterial.Emplace( Proxy.MaterialId );
                if ( bSurfaceMaterial )
                {
                    LUMEN_LOG_WARNING( LogRenderForwardPass,
                                       "Visible proxy material {} is a data-only surface; the pinned session-default "
                                       "raster pipeline is used without a BaseColor tint.",
                                       ToString( Proxy.MaterialId.GetValue() ) );
                }
                else if ( Proxy.MaterialId.IsValid() )
                {
                    LUMEN_LOG_WARNING( LogRenderForwardPass,
                                       "Visible proxy material asset {} is not registered; session default material used.",
                                       ToString( Proxy.MaterialId.GetValue() ) );
                }
                else
                {
                    LUMEN_LOG_WARNING( LogRenderForwardPass, "Visible proxy has no material; session default material used." );
                }
            }
        }
        else
        {
            if ( not LastFallbackMaterial or *LastFallbackMaterial != Proxy.MaterialId )
            {
                LastFallbackMaterial.Emplace( Proxy.MaterialId );
                LUMEN_LOG_WARNING( LogRenderForwardPass,
                                   "Visible proxy has no registered material and no session default: draw skipped." );
            }
            continue;
        }

        LUMEN_EXPECT( Pipeline, GetOrCreatePipeline( InDevice, ShaderSet, Cull, bInSceneDepth, false ) );
        if ( Pipeline.Get() != BoundPipeline )
        {
            LUMEN_TRY( InCommandList.SetPipeline( Pipeline ) );
            LUMEN_TRY( WriteCameraInlineConstants( Camera, InCommandList ) );
            BoundPipeline = Pipeline.Get();
        }

        LUMEN_TRY( WriteWorldInlineConstants( Transform->WorldTransform, InCommandList ) );
        LUMEN_TRY( RecordGeometryDraw( InCommandList, *Asset ) );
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
