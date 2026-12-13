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
#include <RHI/Shaders/RHIShaderDesc.hpp>
#include <RHI/Types/RHIShaderFormat.hpp>
#include <RHI/Types/RHIShaderStage.hpp>

#include <Logging/Logger.hpp>

#include <Renderer/Execution/RenderErrorConversion.hpp>
#include <Renderer/Execution/RenderForwardPass.hpp>
#include <Renderer/Execution/RendererAssets.hpp>
#include <Renderer/Frame/RenderAssetRegistry.hpp>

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
    if ( InShaders.InlineConstantBytes < FRenderShaderSet::ForwardPassInlineConstantBytes ) [[unlikely]]
    {
        FString Message = "Shader set must provide at least ";
        Message += ToString( static_cast<UInt64>( FRenderShaderSet::ForwardPassInlineConstantBytes ) );
        Message += " inline-constant bytes (view, projection and world).";
        return RendererFailure( ERendererError::InvalidDesc, std::move( Message ) );
    }

    /**
     * INFO: The session set becomes the pinned default cache entry, built eagerly so an
     *       invalid default still fails creation here; material entries build lazily.
     */

    const TSharedPtr<const FRenderShaderSet> DefaultShaderSet = MakeShared<const FRenderShaderSet>( InShaders );
    FRenderForwardPass Pass( DefaultShaderSet );
    LUMEN_TRY( Pass.GetOrCreatePipeline( InDevice, DefaultShaderSet, ERenderCullMode::Back, true ) );
    return Pass;
}

/* */

Lumen::TExpected<Lumen::UInt32, Lumen::FRendererError>
Lumen::FRenderForwardPass::Record ( RHI::IRHICommandList &InCommandList,
                                    RHI::IRHIDevice &InDevice,
                                    const FRenderFrameInput &InFrame,
                                    const FRendererAssets &InAssets ) noexcept
{
    /**
     * INFO: Resolve the target barrier plan once, then emit begin, draws, and end in order.
     *       A failure at any step abandons the partially recorded list inside its rendering
     *       scope: it is never submitted, and the next Begin() legally transitions
     *       Rendering->Recording and clears the stream, so the discard needs no EndPass here.
     */

    LUMEN_EXPECT( Plan, BarrierCache.GetOrResolve( InFrame.Texture ) );
    LUMEN_TRY( BeginPass( InCommandList, InFrame, *Plan ) );
    LUMEN_EXPECT( DrawCount, RecordVisibleProxies( InCommandList, InDevice, InFrame, InAssets ) );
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
        for ( const FRenderMaterialAsset &Material : InAssets.GetMaterials() )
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

Lumen::RHI::ERHICullMode Lumen::FRenderForwardPass::ToRHICullMode ( const ERenderCullMode InCull ) noexcept
{
    switch ( InCull )
    {
    case ERenderCullMode::None:
        return RHI::ERHICullMode::None;
    case ERenderCullMode::Front:
        return RHI::ERHICullMode::Front;
    case ERenderCullMode::Back:
        return RHI::ERHICullMode::Back;
    default:
        return RHI::ERHICullMode::Back;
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
                                                    const TSharedRef<RHI::IRHIPipelineLayout> &InLayout,
                                                    const ERenderCullMode InCull ) noexcept
{
    /**
     * INFO: Describe the fixed forward pipeline: one vertex buffer, triangle list, one color
     *       format, authored culling, and an explicit counter-clockwise front face.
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
    PipelineDesc.Topology             = RHI::ERHIPrimitiveTopology::TriangleList;
    PipelineDesc.Rasterizer.Cull      = ToRHICullMode( InCull );
    PipelineDesc.Rasterizer.FrontFace = RHI::ERHIFrontFace::CounterClockwise;
    PipelineDesc.ColorFormats.push_back( RHI::ERHIFormat::RGBA8Unorm );

    LUMEN_EXPECT( CreatedPipeline, InDevice.CreateGraphicsPipeline( PipelineDesc ) );
    return CreatedPipeline;
}

/* */

Lumen::TExpected<Lumen::TSharedRef<Lumen::RHI::IRHIPipeline>, Lumen::FRendererError>
Lumen::FRenderForwardPass::GetOrCreatePipeline ( RHI::IRHIDevice &InDevice,
                                                 const TSharedPtr<const FRenderShaderSet> &InShaderSet,
                                                 const ERenderCullMode InCull,
                                                 const Bool bPinned ) noexcept
{
    /**
     * INFO: Cache hit by (set identity, culling). On a miss, build both stages, the layout
     *       and the pipeline, then retain every object in the entry so the cached pipeline
     *       outlives the stack frame that created it.
     */

    const FForwardPipelineKey Key{ .ShaderSet = InShaderSet.Get(), .Cull = InCull };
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

    const TSpan<const Byte> VertexBytecode = { InShaderSet->VertexBytecode.data(), InShaderSet->VertexBytecode.size() };
    const TSpan<const Byte> PixelBytecode  = { InShaderSet->PixelBytecode.data(), InShaderSet->PixelBytecode.size() };

    LUMEN_EXPECT( VertexShader, CreateShader( InDevice, RHI::ERHIShaderStage::Vertex, InShaderSet->VertexEntryPoint,
                                              VertexBytecode, *InShaderSet ) );
    LUMEN_EXPECT( PixelShader, CreateShader( InDevice, RHI::ERHIShaderStage::Pixel, InShaderSet->PixelEntryPoint, PixelBytecode,
                                             *InShaderSet ) );
    LUMEN_EXPECT( Layout, CreatePipelineLayout( InDevice, InShaderSet->InlineConstantBytes ) );
    LUMEN_EXPECT( CreatedPipeline, CreateGraphicsPipeline( InDevice, VertexShader, PixelShader, Layout, InCull ) );

    PipelineCache.push_back( FForwardPipelineEntry{ .Key          = Key,
                                                    .ShaderSet    = InShaderSet,
                                                    .bPinned      = bPinned,
                                                    .VertexShader = VertexShader,
                                                    .PixelShader  = PixelShader,
                                                    .Layout       = Layout,
                                                    .Pipeline     = CreatedPipeline } );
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
     * INFO: Open the rendering scope only. Pipelines bind lazily per material group in
     *       RecordVisibleProxies, and the camera constants are (re)written right after each
     *       bind: inline constants are consumed by the bound program, so a second material's
     *       pipeline must receive its own copy before its first draw.
     */

    SetRenderingTarget( RenderingDesc, InFrame.View, InFrame.Extent, InFrame.Clear );
    LUMEN_TRY( InCommandList.BeginRendering( RenderingDesc ) );
    return {};
}

/* */

Lumen::TExpected<Lumen::UInt32, Lumen::FRendererError> Lumen::FRenderForwardPass::RecordVisibleProxies /**< NOLINT */
    ( RHI::IRHICommandList &InCommandList,
      RHI::IRHIDevice &InDevice,
      const FRenderFrameInput &InFrame,
      const FRendererAssets &InAssets ) noexcept
{
    /**
     * INFO: Draw visible proxies, resolving geometry and material separately. A missing
     *       geometry skips the draw with a log-once diagnostic (never silently, never per
     *       frame); a missing material falls back to the pinned session default the same
     *       way. The pipeline binds only when the (set, culling) key changes.
     */

    UInt32 DrawCount                       = 0U;
    const RHI::IRHIPipeline *BoundPipeline = nullptr;
    const FRenderCameraRecord *Camera      = InFrame.Snapshot.FindActiveCamera();

    for ( const FRenderProxyEntry &Proxy : InAssets.GetEntries() )
    {
        if ( not HasAnyFlags( Proxy.Flags, ERenderMeshFlags::Visible ) )
        {
            continue;
        }

        const FRenderGeometryAsset *Asset = InAssets.FindAsset( Proxy.GeometryId );
        if ( Asset == nullptr ) [[unlikely]]
        {
            if ( not LastMissingGeometry or *LastMissingGeometry != Proxy.GeometryId )
            {
                LastMissingGeometry.Emplace( Proxy.GeometryId );
                LUMEN_LOG_WARNING( LogRenderForwardPass, "Visible proxy references unregistered geometry asset {}: draw skipped.",
                                   ToString( Proxy.GeometryId.GetValue() ) );
            }
            continue;
        }
        if ( LastMissingGeometry and *LastMissingGeometry == Proxy.GeometryId )
        {
            LastMissingGeometry.Reset();
        }

        const FRenderMaterialAsset *Material = InAssets.FindMaterial( Proxy.MaterialId );

        /**
         * INFO: A surface material carries data, not shaders. Under Raster it deliberately uses the
         *       pinned session-default pipeline (no BaseColor tint yet); its authored culling is
         *       ignored until a raster constant path exists. Without this branch the null shader
         *       set would be dereferenced by GetOrCreatePipeline.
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

        /**
         * INFO: The synced proxy index addresses this frame's snapshot; a missing transform is
         *       an internal inconsistency, reported instead of drawing at the origin.
         */

        const TOptional<FRenderTransformRecord> Transform = InFrame.Snapshot.GetTransform( Proxy.TransformIndex );
        if ( not Transform or Transform->ProxyId != Proxy.ProxyId ) [[unlikely]]
        {
            return RendererFailure( ERendererError::GraphFailed, "A visible proxy has no transform in the current snapshot." );
        }

        /**
         * INFO: A surface resolves to the pinned (default set, Back) key, a guaranteed cache hit:
         *       no pipeline is created and no null shader set is ever dereferenced.
         */

        LUMEN_EXPECT( Pipeline, bSurfaceMaterial ? GetOrCreatePipeline( InDevice, DefaultShaderSet, ERenderCullMode::Back, false )
                                                 : GetOrCreatePipeline( InDevice, ShaderSet, Cull, false ) );
        if ( Pipeline.Get() != BoundPipeline )
        {
            LUMEN_TRY( InCommandList.SetPipeline( Pipeline ) );
            LUMEN_TRY( WriteCameraInlineConstants( Camera, InCommandList ) );
            BoundPipeline = Pipeline.Get();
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
