/**
 * @file RenderPassTargets.cpp
 * @brief Implements creation of the pass textures and their barriers.
 */

#include <Renderer/Execution/RenderPassTargets.hpp>

#include <Maths/Scalar.hpp>
#include <RHI/Commands/IRHICommandList.hpp>
#include <RHI/Commands/RHIDrawArguments.hpp>
#include <RHI/Device/IRHIDevice.hpp>
#include <RHI/Resources/RHIResourceUsage.hpp>
#include <RHI/Types/RHIClearValue.hpp>
#include <RHI/Types/RHIFormatInfo.hpp>
#include <Renderer/Execution/RenderErrorConversion.hpp>
#include <Renderer/Frame/RenderSceneDepth.hpp>

#include <utility>

/**
 * Public
 */

Lumen::RHI::FRHITextureDesc Lumen::MakeAttachmentDesc ( const RHI::FRHIExtent3D &InExtent,
                                                        const RHI::ERHIFormat InFormat,
                                                        const RHI::ERHISampleCount InSampleCount ) noexcept
{
    const TOptional<RHI::FRHIFormatInfo> Info = RHI::TryGetRHIFormatInfo( InFormat );
    const Bool bDepth                         = Info and Info->HasDepth();

    RHI::FRHITextureDesc Desc;
    Desc.Extent      = InExtent;
    Desc.Format      = InFormat;
    Desc.SampleCount = InSampleCount;
    Desc.Usage       = RHI::ERHIResourceUsage::ShaderResource;
    if ( bDepth )
    {
        Desc.Usage |= RHI::ERHIResourceUsage::DepthStencil;
        Desc.OptimizedClear = RHI::FRHIDepthStencilClearValue{ .Depth = SceneDepthClear };
    }
    else
    {
        Desc.Usage |= RHI::ERHIResourceUsage::RenderTarget;
    }
    return Desc;
}

/* */

Lumen::RHI::FRHIExtent3D Lumen::ComputeInternalExtent ( const RHI::FRHIExtent3D &InOutputExtent,
                                                        const Float32 InRenderScale ) noexcept
{
    const UInt32 Width  = Maths::Max( 1U, static_cast<UInt32>( static_cast<Float32>( InOutputExtent.Width ) * InRenderScale ) );
    const UInt32 Height = Maths::Max( 1U, static_cast<UInt32>( static_cast<Float32>( InOutputExtent.Height ) * InRenderScale ) );
    return { Width, Height, 1U };
}

/* */

Lumen::TExpected<Lumen::TSharedRef<Lumen::RHI::IRHISampler>, Lumen::FRendererError>
Lumen::CreatePassSampler ( RHI::IRHIDevice &InDevice,
                           const RHI::ERHISamplerFilter InFilter,
                           const RHI::ERHISamplerAddressMode InAddressMode,
                           const TOptional<RHI::ERHICompareFunction> &InCompare ) noexcept
{
    RHI::FRHISamplerDesc Desc;
    Desc.MinFilter = InFilter;
    Desc.MagFilter = InFilter;
    Desc.MipFilter = RHI::ERHISamplerFilter::Nearest;
    Desc.AddressU  = InAddressMode;
    Desc.AddressV  = InAddressMode;
    Desc.AddressW  = InAddressMode;

    Desc.CompareFunction = InCompare;
    LUMEN_EXPECT( Sampler, InDevice.CreateSampler( Desc ) );
    return Sampler;
}

/* */

Lumen::TExpected<Lumen::TSharedRef<Lumen::RHI::IRHIBindingSet>, Lumen::FRendererError>
Lumen::CreateTextureSet ( RHI::IRHIDevice &InDevice,
                          const TSharedRef<RHI::IRHIBindingLayout> &InLayout,
                          const TSpan<const RHI::FRHICombinedTextureSamplerBinding> InTextures ) noexcept
{
    TVector<RHI::FRHIBindingWrite> Writes;
    Writes.reserve( InTextures.size() );
    for ( USize Unit = 0ULL; Unit < InTextures.size(); ++Unit )
    {
        Writes.push_back( RHI::FRHIBindingWrite{ .Slot = static_cast<UInt32>( Unit ), .Resource = InTextures[Unit] } );
    }
    LUMEN_EXPECT( BindingSet, InDevice.CreateBindingSet( InLayout ) );
    LUMEN_TRY( BindingSet->Write( { Writes.data(), Writes.size() } ) );
    return BindingSet;
}

/* */

Lumen::TExpected<void, Lumen::FRendererError> Lumen::RecordFullscreenDraw ( RHI::IRHICommandList &InCommandList,
                                                                            const RHI::FRHIRenderingDesc &InRendering,
                                                                            const FFullscreenDraw &InDraw ) noexcept
{
    LUMEN_TRY( InCommandList.BeginRendering( InRendering ) );
    LUMEN_TRY( InCommandList.SetPipeline( InDraw.Pipeline ) );
    if ( InDraw.Textures != nullptr )
    {
        LUMEN_TRY( InCommandList.SetBindingSet( InDraw.TextureSetIndex, *InDraw.Textures ) );
    }
    LUMEN_TRY( InCommandList.SetInlineConstants( InDraw.ConstantStages, 0U, InDraw.Constants ) );
    LUMEN_TRY( InCommandList.Draw( RHI::FRHIDrawArguments{ .VertexCount = FullscreenTriangleVertexCount } ) );
    LUMEN_TRY( InCommandList.EndRendering() );
    return {};
}

/* */

Lumen::TExpected<void, Lumen::FRendererError> Lumen::RecordFrameTargetDraw ( RHI::IRHICommandList &InCommandList,
                                                                             const FRenderFrameInput &InFrame,
                                                                             FRenderBarrierCache &InOutBarriers,
                                                                             RHI::FRHIRenderingDesc &InOutRendering,
                                                                             const FFullscreenDraw &InDraw ) noexcept
{
    LUMEN_EXPECT( Plan, InOutBarriers.GetOrResolve( InFrame.Texture ) );
    LUMEN_TRY( RecordBarriers( *Plan, ERenderTransitionRecordPoint::BeforePass, InCommandList ) );
    SetRenderingTarget( InOutRendering, InFrame.View, InFrame.Extent, InFrame.Clear );
    LUMEN_TRY( RecordFullscreenDraw( InCommandList, InOutRendering, InDraw ) );
    LUMEN_TRY( RecordBarriers( *Plan, ERenderTransitionRecordPoint::AfterPass, InCommandList ) );
    return {};
}

/* */

Lumen::TExpected<Lumen::FRenderPassTarget, Lumen::FRendererError> Lumen::FRenderPassTarget::Create (
    RHI::IRHIDevice &InDevice, const RHI::FRHITextureDesc &InDesc, const RHI::ERHITextureViewType InViewType ) noexcept
{
    LUMEN_EXPECT( CreatedTexture, InDevice.CreateTexture( InDesc ) );

    RHI::FRHITextureViewDesc ViewDesc;
    ViewDesc.Texture          = CreatedTexture;
    ViewDesc.Type             = InViewType;
    ViewDesc.Range.MipCount   = InDesc.MipCount;
    ViewDesc.Range.LayerCount = InDesc.LayerCount;
    LUMEN_EXPECT( CreatedView, InDevice.CreateTextureView( ViewDesc ) );

    FRenderPassTarget Target;
    Target.Texture.Emplace( std::move( CreatedTexture ) );
    Target.View.Emplace( std::move( CreatedView ) );
    Target.State = InDesc.InitialState;
    return Target;
}

/* */

void Lumen::FRenderPassTransitions::Queue ( FRenderPassTarget &InOutTarget, const RHI::ERHIResourceState InAfter ) noexcept
{
    if ( InOutTarget.State == InAfter and InAfter != RHI::ERHIResourceState::UnorderedAccess )
    {
        return;
    }
    const RHI::FRHITextureDesc &Desc = ( *InOutTarget.Texture )->GetDesc();
    Queued.emplace_back( RHI::FRHITextureTransition{
        .Texture          = *InOutTarget.Texture,
        .Range            = RHI::FRHISubresourceRange{ .MipCount = Desc.MipCount, .LayerCount = Desc.LayerCount },
        .Before           = InOutTarget.State,
        .After            = InAfter,
        .SourceQueue      = RHI::ERHIQueueType::Graphics,
        .DestinationQueue = RHI::ERHIQueueType::Graphics,
    } );
    InOutTarget.State = InAfter;
}

/* */

Lumen::TExpected<void, Lumen::FRendererError>
Lumen::FRenderPassTransitions::Record ( RHI::IRHICommandList &InCommandList ) noexcept
{
    if ( Queued.empty() )
    {
        return {};
    }
    const RHI::FRHIExpected Recorded = InCommandList.Transition( { Queued.data(), Queued.size() } );
    Queued.clear();
    LUMEN_TRY( Recorded );
    return {};
}
