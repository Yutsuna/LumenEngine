/**
 * @file RenderFeatureHost.cpp
 * @brief Neutral-to-RHI adapter implementation.
 */

#include <Renderer/Backend/RenderBackendError.hpp>
#include <Renderer/Backend/RenderFeatureHost.hpp>
#include <Renderer/Backend/RenderFrameBuilderAdapter.hpp>
#include <Renderer/Backend/RenderRHIConversion.hpp>
#include <Renderer/Execution/RenderErrorConversion.hpp>
#include <Renderer/Execution/RenderFrameBuilder.hpp>
#include <Renderer/Execution/RenderPassTargets.hpp>

#include <RHI/Commands/IRHICommandAllocator.hpp>
#include <RHI/Commands/IRHICommandList.hpp>
#include <RHI/Commands/RHICopyDescs.hpp>
#include <RHI/Commands/RHITransition.hpp>
#include <RHI/Queue/IRHIQueue.hpp>
#include <RHI/Queue/RHISubmitDesc.hpp>
#include <RHI/Types/RHIFormatInfo.hpp>

#include <cstring>

#include <Memory/SharedPtr.hpp>
#include <Memory/UniquePtr.hpp>

#include <Algo/ForEach.hpp>
#include <Templates/Unexpected.hpp>

/**
 * Public
 */

Lumen::FRenderFeatureHost::FRenderFeatureHost ( TSharedRef<RHI::IRHIDevice> InDevice,
                                                const Bool bInSoftwareAdapter,
                                                FString InDeviceName ) noexcept
    : Device( std::move( InDevice ) )
{
    Capabilities.bSoftwareAdapter = bInSoftwareAdapter;
    Capabilities.DeviceName       = std::move( InDeviceName );
}

/* */

const Lumen::FRenderHostCapabilities &Lumen::FRenderFeatureHost::GetCapabilities () const noexcept
{
    return Capabilities;
}

/* */

Lumen::TRenderExtensionExpected<Lumen::FRenderShaderRef>
Lumen::FRenderFeatureHost::CreateShader ( const FRenderShaderDesc &InDesc ) noexcept
{
    LUMEN_EXPECT( Created, CreateRHIShader( *Device, InDesc ) );

    return MakeShared<FRenderShaderObject>( FRenderShaderObject{ Created } );
}

/* */

Lumen::TRenderExtensionExpected<Lumen::FRenderSamplerRef>
Lumen::FRenderFeatureHost::CreateSampler ( const FRenderSamplerDesc &InDesc ) noexcept
{
    LUMEN_EXPECT( Desc, ToRHI( InDesc ) );
    LUMEN_EXPECT( Created, Device->CreateSampler( Desc ) );

    return MakeShared<FRenderSamplerObject>( FRenderSamplerObject{ Created } );
}

/* */

Lumen::TRenderExtensionExpected<Lumen::FRenderBindingLayoutRef>
Lumen::FRenderFeatureHost::CreateBindingLayout ( const FRenderBindingLayoutDesc &InDesc ) noexcept
{
    /**
     * INFO: Convert binding layout descriptor to RHI binding layout descriptor.
     */

    RHI::FRHIBindingLayoutDesc Desc;
    for ( const FRenderBindingLayoutDesc::FEntry &Entry : InDesc.Entries )
    {
        LUMEN_EXPECT( Type, ToRHI( Entry.Type ) );
        LUMEN_EXPECT( Stages, ToRHI( Entry.Stages ) );
        Desc.Entries.push_back( { .Slot = Entry.Slot, .Type = Type, .Stages = Stages } );
    }

    /**
     * INFO: Create binding layout from RHI binding layout descriptor.
     */

    LUMEN_EXPECT( Created, Device->CreateBindingLayout( Desc ) );

    return MakeShared<FRenderBindingLayoutObject>( FRenderBindingLayoutObject{ Created } );
}

/* */

Lumen::TRenderExtensionExpected<Lumen::FRenderPipelineLayoutRef>
Lumen::FRenderFeatureHost::CreatePipelineLayout ( const FRenderPipelineLayoutDesc &InDesc ) noexcept
{

    /**
     * INFO: Convert pipeline layout descriptor to RHI pipeline layout descriptor.
     */

    RHI::FRHIPipelineLayoutDesc Desc;
    for ( const FRenderBindingLayoutRef &LayoutRef : InDesc.BindingLayouts )
    {
        const FRenderBindingLayoutObject *const Layout = AsOpaque<FRenderBindingLayoutObject>( LayoutRef );
        if ( Layout == nullptr )
        {
            return MakeUnexpected( FRenderExtensionError{ .Code    = ERenderExtensionErrorCode::InvalidDesc,
                                                          .Message = "Invalid binding layout in pipeline layout." } );
        }
        Desc.BindingLayouts.push_back( Layout->Layout );
    }

    /**
     * INFO: Convert inline constant ranges to RHI inline constant ranges.
     */

    for ( const FRenderPipelineLayoutDesc::FRange &Range : InDesc.InlineConstants )
    {
        LUMEN_EXPECT( Stages, ToRHI( Range.Stages ) );
        Desc.InlineConstants.push_back( { .Offset = Range.Offset, .Size = Range.Size, .Stages = Stages } );
    }

    /**
     * INFO: Create RHI pipeline layout from converted descriptor.
     */

    LUMEN_EXPECT( Created, Device->CreatePipelineLayout( Desc ) );

    return MakeShared<FRenderPipelineLayoutObject>( FRenderPipelineLayoutObject{ Created } );
}

/* */

Lumen::TRenderExtensionExpected<Lumen::FRenderPipelineRef>
Lumen::FRenderFeatureHost::CreateGraphicsPipeline ( const FRenderGraphicsPipelineDesc &InDesc ) noexcept
{
    const FRenderShaderObject *const Vertex         = AsOpaque<FRenderShaderObject>( InDesc.VertexShader );
    const FRenderShaderObject *const Pixel          = AsOpaque<FRenderShaderObject>( InDesc.PixelShader );
    const FRenderPipelineLayoutObject *const Layout = AsOpaque<FRenderPipelineLayoutObject>( InDesc.Layout );
    if ( Vertex == nullptr or Pixel == nullptr or Layout == nullptr )
    {
        return MakeUnexpected(
            FRenderExtensionError{ .Code = ERenderExtensionErrorCode::InvalidDesc, .Message = "Invalid pipeline descriptor." } );
    }

    LUMEN_EXPECT( Desc, MakeRHIPipelineState( InDesc ) );
    Desc.VertexShader = Vertex->Shader;
    Desc.PixelShader  = Pixel->Shader;
    Desc.Layout       = Layout->Layout;
    LUMEN_EXPECT( Created, Device->CreateGraphicsPipeline( Desc ) );

    return MakeShared<FRenderPipelineObject>( FRenderPipelineObject{ Created, Layout->Layout->GetDesc().BindingLayouts.size() } );
}

/* */

Lumen::TRenderExtensionExpected<Lumen::FRenderBufferRef>
Lumen::FRenderFeatureHost::CreateBuffer ( const FRenderBufferDesc &InDesc ) noexcept
{
    if ( InDesc.Size == 0ULL ) [[unlikely]]
    {
        return MakeUnexpected( FRenderExtensionError{ .Code    = ERenderExtensionErrorCode::InvalidDesc,
                                                      .Message = "A buffer needs a nonzero size." } );
    }
    LUMEN_EXPECT( Usage, ToRHI( InDesc.Usage ) );

    /**
     * INFO: Buffers live in CPU-visible memory so a feature rewrites them every frame without staging copies.
     */

    RHI::FRHIBufferDesc Desc;
    Desc.Size         = InDesc.Size;
    Desc.MemoryClass  = RHI::ERHIMemoryClass::Upload;
    Desc.InitialState = RHI::ERHIResourceState::Common;
    Desc.Usage        = RHI::ERHIResourceUsage::CopyDestination | Usage;

    LUMEN_EXPECT( Created, Device->CreateBuffer( Desc ) );

    return MakeShared<FRenderBufferObject>( FRenderBufferObject{ Created } );
}

/* */

Lumen::FRenderExtensionExpected Lumen::FRenderFeatureHost::WriteBuffer ( const FRenderBufferRef &InBuffer,
                                                                         const USize InOffset,
                                                                         const TSpan<const Byte> InBytes ) noexcept
{
    const FRenderBufferObject *const Object = AsOpaque<FRenderBufferObject>( InBuffer );
    if ( Object == nullptr ) [[unlikely]]
    {
        return MakeUnexpected(
            FRenderExtensionError{ .Code = ERenderExtensionErrorCode::InvalidDesc, .Message = "Invalid buffer in write." } );
    }
    if ( InBytes.empty() )
    {
        return {};
    }

    const UInt64 BufferSize = Object->Buffer->GetDesc().Size;
    if ( static_cast<UInt64>( InOffset ) > BufferSize or
         static_cast<UInt64>( InBytes.size() ) > BufferSize - static_cast<UInt64>( InOffset ) ) [[unlikely]]
    {
        return MakeUnexpected( FRenderExtensionError{ .Code    = ERenderExtensionErrorCode::InvalidDesc,
                                                      .Message = "Buffer write exceeds the buffer size." } );
    }

    /**
     * INFO: The previous frame has completed when features record, so the CPU-visible range is not in flight.
     */

    const TExpected<TSpan<Byte>, RHI::FRHIError> Mapped =
        Object->Buffer->Map( static_cast<UInt64>( InOffset ), static_cast<UInt64>( InBytes.size() ) );
    if ( not Mapped ) [[unlikely]]
    {
        return MakeUnexpected( RecordError( Mapped.Error() ) );
    }
    std::memcpy( Mapped->data(), InBytes.data(), InBytes.size() );
    Object->Buffer->Unmap();
    return {};
}

/* */

Lumen::FRenderExtensionExpected Lumen::FRenderFeatureHost::WriteTexture ( const FRenderTextureRef &InTexture,
                                                                          const TSpan<const Byte> InTexels ) noexcept
{
    FRenderTextureObject *const Object = AsOpaque<FRenderTextureObject>( InTexture );
    if ( Object == nullptr ) [[unlikely]]
    {
        return MakeUnexpected(
            FRenderExtensionError{ .Code = ERenderExtensionErrorCode::InvalidDesc, .Message = "Invalid texture in write." } );
    }

    const RHI::FRHITextureDesc &TextureDesc   = Object->Texture->GetDesc();
    const TOptional<RHI::FRHIFormatInfo> Info = RHI::TryGetRHIFormatInfo( TextureDesc.Format );
    if ( Info and not Info->HasColor() ) [[unlikely]]
    {
        return MakeUnexpected(
            FRenderExtensionError{ .Code    = ERenderExtensionErrorCode::InvalidDesc,
                                   .Message = "A depth texture is filled by drawing, not by writing texels." } );
    }
    const UInt64 Expected = Info ? static_cast<UInt64>( TextureDesc.Extent.Width ) * TextureDesc.Extent.Height *
                                       TextureDesc.Extent.Depth * Info->BytesPerBlock
                                 : 0ULL;
    if ( Expected == 0ULL or Expected != static_cast<UInt64>( InTexels.size() ) ) [[unlikely]]
    {
        return MakeUnexpected(
            FRenderExtensionError{ .Code    = ERenderExtensionErrorCode::InvalidDesc,
                                   .Message = "Texel byte count does not match the texture extent and format." } );
    }

    /**
     * INFO: Stage the texels in a transient CPU-visible buffer.
     */

    RHI::FRHIBufferDesc StagingDesc;
    StagingDesc.Size        = Expected;
    StagingDesc.Usage       = RHI::ERHIResourceUsage::CopySource | RHI::ERHIResourceUsage::CopyDestination;
    StagingDesc.MemoryClass = RHI::ERHIMemoryClass::Upload;
    LUMEN_EXPECT( Staging, Device->CreateBuffer( StagingDesc ) );
    {
        LUMEN_EXPECT( Mapped, Staging->Map( 0ULL, Expected ) );
        std::memcpy( Mapped.data(), InTexels.data(), InTexels.size() );
        Staging->Unmap();
    }

    /**
     * INFO: One control-time submission copies and transitions the texture to a sampled state, then waits.
     */

    LUMEN_EXPECT( Queue, Device->GetQueue( RHI::ERHIQueueType::Graphics, 0U ) );
    LUMEN_EXPECT( Allocator, Device->CreateCommandAllocator( RHI::ERHIQueueType::Graphics ) );
    LUMEN_EXPECT( List, Device->CreateCommandList( Allocator ) );

    RHI::FRHITextureTransition ToCopy;
    ToCopy.Texture = Object->Texture;
    ToCopy.Before  = Object->CommittedState;
    ToCopy.After   = RHI::ERHIResourceState::CopyDestination;
    RHI::FRHITextureTransition ToSample;
    ToSample.Texture                 = Object->Texture;
    ToSample.Before                  = RHI::ERHIResourceState::CopyDestination;
    ToSample.After                   = RHI::ERHIResourceState::ShaderResource;
    const RHI::FRHITransition Before = ToCopy;
    const RHI::FRHITransition After  = ToSample;

    RHI::FRHIBufferTextureCopy Copy;
    Copy.Extent = { TextureDesc.Extent.Width, TextureDesc.Extent.Height, TextureDesc.Extent.Depth };

    LUMEN_TRY( List->Begin() );
    LUMEN_TRY( List->Transition( TSpan<const RHI::FRHITransition>( &Before, 1U ) ) );
    LUMEN_TRY( List->CopyBufferToTexture( Staging, Object->Texture, Copy ) );
    LUMEN_TRY( List->Transition( TSpan<const RHI::FRHITransition>( &After, 1U ) ) );
    LUMEN_TRY( List->End() );

    const UInt64 Completed = Queue->GetCompletedValue().Value;
    if ( Completed == ~0ULL ) [[unlikely]]
    {
        return MakeUnexpected( FRenderExtensionError{ .Code    = ERenderExtensionErrorCode::RecordFailed,
                                                      .Message = "Queue completion timeline saturated during texture upload." } );
    }
    RHI::FRHISubmitDesc Submit;
    Submit.CommandLists.push_back( List );
    Submit.Completion = { Completed + 1ULL };
    LUMEN_TRY( Queue->Submit( Submit ) );
    LUMEN_TRY( Queue->Wait( Submit.Completion, 5.0 ) );
    LUMEN_TRY( Allocator->Reset( Queue->GetCompletedValue() ) );

    Object->CommittedState = RHI::ERHIResourceState::ShaderResource;
    return {};
}

/* */

Lumen::TRenderExtensionExpected<Lumen::FRenderTextureRef>
Lumen::FRenderFeatureHost::CreateTexture ( const FRenderTextureDesc &InDesc ) noexcept
{
    /**
     * INFO: A color texture may also be filled by WriteTexture; a depth one is only ever drawn.
     */

    LUMEN_EXPECT( Format, ToRHI( InDesc.Format ) );
    RHI::FRHITextureDesc Desc = MakeAttachmentDesc( { InDesc.Extent.Width, InDesc.Extent.Height, InDesc.Extent.Depth }, Format );
    if ( HasAnyFlags( Desc.Usage, RHI::ERHIResourceUsage::RenderTarget ) )
    {
        Desc.Usage |= RHI::ERHIResourceUsage::CopyDestination;
    }
    LUMEN_EXPECT( Created, Device->CreateTexture( Desc ) );

    return MakeShared<FRenderTextureObject>( FRenderTextureObject{ Created } );
}

/* */

Lumen::TRenderExtensionExpected<Lumen::FRenderTextureViewRef>
Lumen::FRenderFeatureHost::CreateTextureView ( const FRenderTextureRef &InTexture ) noexcept
{
    FRenderTextureObject *const Texture = AsOpaque<FRenderTextureObject>( InTexture );
    if ( Texture == nullptr )
    {
        return MakeUnexpected( FRenderExtensionError{ .Code    = ERenderExtensionErrorCode::InvalidDesc,
                                                      .Message = "Invalid texture in view creation." } );
    }

    /**
     * INFO: Create texture view from RHI texture view descriptor.
     */

    RHI::FRHITextureViewDesc Desc;
    Desc.Texture = Texture->Texture;

    /**
     * INFO: Create texture view from RHI texture view descriptor.
     */

    LUMEN_EXPECT( Created, Device->CreateTextureView( Desc ) );

    return MakeShared<FRenderTextureViewObject>(
        FRenderTextureViewObject{ Created, StaticCastSharedPtr<FRenderTextureObject>( InTexture ) } );
}

/* */

Lumen::TRenderExtensionExpected<Lumen::FRenderBindingSetRef>
Lumen::FRenderFeatureHost::CreateBindingSet ( const FRenderBindingLayoutRef &InLayout ) noexcept
{
    const FRenderBindingLayoutObject *const Layout = AsOpaque<FRenderBindingLayoutObject>( InLayout );
    if ( Layout == nullptr )
    {
        return MakeUnexpected( FRenderExtensionError{ .Code    = ERenderExtensionErrorCode::InvalidDesc,
                                                      .Message = "Invalid binding layout in binding set creation." } );
    }

    /**
     * INFO: Create binding set from RHI binding layout.
     */

    LUMEN_EXPECT( Created, Device->CreateBindingSet( Layout->Layout ) );

    return MakeShared<FRenderBindingSetObject>( FRenderBindingSetObject{ Created } );
}

/* */

Lumen::FRenderExtensionExpected Lumen::FRenderFeatureHost::WriteBindingSet ( const FRenderBindingSetRef &InSet,
                                                                             TSpan<const FRenderBindingWrite> InWrites ) noexcept
{
    FRenderBindingSetObject *const SetObject = AsOpaque<FRenderBindingSetObject>( InSet );
    if ( SetObject == nullptr )
    {
        return MakeUnexpected(
            FRenderExtensionError{ .Code = ERenderExtensionErrorCode::InvalidDesc, .Message = "Invalid binding set in write." } );
    }

    /**
     * INFO: Allocate binding writes from input span.
     */

    TVector<RHI::FRHIBindingWrite> Writes;
    Writes.reserve( InWrites.size() );

    /**
     * INFO: Populate binding writes from input span.
     */

    for ( const FRenderBindingWrite &Write : InWrites )
    {
        const FRenderTextureViewObject *const View = AsOpaque<FRenderTextureViewObject>( Write.View );
        const FRenderSamplerObject *const Sampler  = AsOpaque<FRenderSamplerObject>( Write.Sampler );
        if ( View == nullptr or Sampler == nullptr ) [[unlikely]]
        {
            return MakeUnexpected( FRenderExtensionError{ .Code    = ERenderExtensionErrorCode::InvalidDesc,
                                                          .Message = "Invalid combined texture/sampler binding." } );
        }

        RHI::FRHIBindingWrite BindingWrite = {
            .Slot     = Write.Slot,
            .Resource = RHI::FRHICombinedTextureSamplerBinding{ .View = View->View, .Sampler = Sampler->Sampler },
        };

        Writes.push_back( std::move( BindingWrite ) );
    }

    /**
     * INFO: Write binding writes to binding set.
     */

    LUMEN_TRY( SetObject->Set->Write( Writes ) );

    return {};
}

/* */

Lumen::TPair<Lumen::FRenderTextureRef, Lumen::FRenderTextureViewRef>
Lumen::FRenderFeatureHost::WrapExternalTexture ( TSharedRef<RHI::IRHITexture> InTexture,
                                                 TSharedRef<RHI::IRHITextureView> InView ) noexcept
{
    /**
     * INFO: Find cached external wrap, if any.
     */

    for ( const FCachedExternalWrap &Cached : ExternalWrapCache )
    {
        if ( Cached.TextureKey == InTexture.Get() and Cached.ViewKey == InView.Get() )
        {
            return { Cached.Texture, Cached.View };
        }
    }

    /**
     * INFO: Wrap new texture and view, and cache them.
     */

    TSharedRef<FRenderTextureObject> Texture =
        MakeShared<FRenderTextureObject>( FRenderTextureObject{ InTexture, InTexture->GetInitialState() } );
    TSharedRef<FRenderTextureViewObject> View =
        MakeShared<FRenderTextureViewObject>( FRenderTextureViewObject{ InView, TSharedPtr<FRenderTextureObject>( Texture ) } );

    /**
     * INFO: Cache the new texture and view.
     */

    FCachedExternalWrap &Slot = ExternalWrapCache.at( NextExternalWrapSlot );
    Slot.TextureKey           = InTexture.Get();
    Slot.ViewKey              = InView.Get();
    Slot.Texture              = FRenderTextureRef( Texture );
    Slot.View                 = FRenderTextureViewRef( View );
    NextExternalWrapSlot      = ( NextExternalWrapSlot + 1ULL ) % ExternalWrapCache.size();

    return { Texture, View };
}

/* */

Lumen::TUniquePtr<Lumen::IRenderFrameBuilder>
Lumen::FRenderFeatureHost::CreateFrameBuilder ( const FRenderFrameCapacities &InCapacities ) noexcept
{
    return MakeUnique<FRenderFrameBuilderAdapter>( *this, InCapacities );
}

/* */

void Lumen::FRenderFeatureHost::QueueState ( TSharedPtr<FRenderTextureObject> InTexture,
                                             const RHI::ERHIResourceState InState ) noexcept
{
    if ( InTexture.IsValid() )
    {
        PendingStates.emplace_back( InTexture, InState );
    }
}

/* */

void Lumen::FRenderFeatureHost::CommitStates () noexcept
{
    Algo::ForEach( PendingStates, [] ( FRenderPendingState &Pending )
    {
        Pending.Texture->CommittedState = Pending.State;
    } );
    PendingStates.clear();
}

/* */

void Lumen::FRenderFeatureHost::DiscardStates () noexcept
{
    PendingStates.clear();
}
