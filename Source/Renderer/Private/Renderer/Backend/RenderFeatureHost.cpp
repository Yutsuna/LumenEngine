/**
 * @file RenderFeatureHost.cpp
 * @brief Neutral-to-RHI adapter implementation.
 */

#include <Renderer/Backend/RenderBackendError.hpp>
#include <Renderer/Backend/RenderFeatureHost.hpp>
#include <Renderer/Backend/RenderFrameBuilderAdapter.hpp>
#include <Renderer/Execution/RenderErrorConversion.hpp>
#include <Renderer/Execution/RenderFrameBuilder.hpp>

#include <RHI/Commands/IRHICommandAllocator.hpp>
#include <RHI/Commands/IRHICommandList.hpp>
#include <RHI/Commands/RHICopyDescs.hpp>
#include <RHI/Commands/RHITransition.hpp>
#include <RHI/Pipelines/RHIGraphicsPipelineDesc.hpp>
#include <RHI/Pipelines/RHIPrimitiveTopology.hpp>
#include <RHI/Queue/IRHIQueue.hpp>
#include <RHI/Queue/RHISubmitDesc.hpp>
#include <RHI/Types/RHIFormatInfo.hpp>

#include <cstring>

#include <Memory/SharedPtr.hpp>
#include <Memory/UniquePtr.hpp>

#include <Algo/ForEach.hpp>
#include <Templates/Unexpected.hpp>

/**
 * Private
 */

namespace
{

/* */

inline Lumen::RHI::ERHIFormat ToRHIFormat ( const Lumen::ERenderFormat InFormat ) noexcept
{
    using namespace Lumen;
    switch ( InFormat )
    {
    case ERenderFormat::R8Unorm:
        return RHI::ERHIFormat::R8Unorm;
    case ERenderFormat::RGBA8Unorm:
        return RHI::ERHIFormat::RGBA8Unorm;
    case ERenderFormat::RGBA16Float:
        return RHI::ERHIFormat::RGBA16Float;
    case ERenderFormat::RG32Float:
        return RHI::ERHIFormat::RG32Float;
    case ERenderFormat::RGBA32Float:
        return RHI::ERHIFormat::RGBA32Float;
    case ERenderFormat::RGB32Float:
        return RHI::ERHIFormat::RGB32Float;
    case ERenderFormat::Unknown:
    default:
        return RHI::ERHIFormat::Unknown;
    }
}

/* */

inline Lumen::RHI::ERHIShaderFormat ToRHIShaderFormat ( const Lumen::ERenderShaderFormat InFormat ) noexcept
{
    using namespace Lumen;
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

inline Lumen::RHI::ERHIShaderStage ToRHIShaderStage ( const Lumen::ERenderShaderStage InStage ) noexcept
{
    using namespace Lumen;
    switch ( InStage )
    {
    case ERenderShaderStage::Vertex:
        return RHI::ERHIShaderStage::Vertex;
    case ERenderShaderStage::Pixel:
        return RHI::ERHIShaderStage::Pixel;
    case ERenderShaderStage::Compute:
        return RHI::ERHIShaderStage::Compute;
    case ERenderShaderStage::AllGraphics:
    default:
        return RHI::ERHIShaderStage::AllGraphics;
    }
}

/* */

inline Lumen::RHI::ERHIShaderBindingKind ToRHIBindingKind ( const Lumen::ERenderShaderBindingKind InKind ) noexcept
{
    using namespace Lumen;
    switch ( InKind )
    {
    case ERenderShaderBindingKind::ConstantBuffer:
    default:
        return RHI::ERHIShaderBindingKind::ConstantBuffer;
    }
}

/* */

inline Lumen::RHI::ERHISamplerFilter ToRHIFilter ( const Lumen::ERenderFilter InFilter ) noexcept
{
    using namespace Lumen;
    switch ( InFilter )
    {
    case ERenderFilter::Nearest:
        return RHI::ERHISamplerFilter::Nearest;
    case ERenderFilter::Linear:
    default:
        return RHI::ERHISamplerFilter::Linear;
    }
}

/* */

inline Lumen::RHI::ERHISamplerAddressMode ToRHIAddress ( const Lumen::ERenderAddressMode InMode ) noexcept
{
    using namespace Lumen;
    switch ( InMode )
    {
    case ERenderAddressMode::ClampToEdge:
    default:
        return RHI::ERHISamplerAddressMode::ClampToEdge;
    }
}

/* */

inline Lumen::RHI::ERHIBindingType ToRHIBindingType ( const Lumen::ERenderBindingType InType ) noexcept
{
    using namespace Lumen;
    switch ( InType )
    {
    case ERenderBindingType::CombinedTextureSampler:
    default:
        return RHI::ERHIBindingType::CombinedTextureSampler;
    }
}

/* */

inline Lumen::RHI::ERHIPrimitiveTopology ToRHITopology ( const Lumen::ERenderPrimitiveTopology InTopology ) noexcept
{
    using namespace Lumen;
    switch ( InTopology )
    {
    case ERenderPrimitiveTopology::TriangleList:
    default:
        return RHI::ERHIPrimitiveTopology::TriangleList;
    }
}

/* */

/** @brief Maps a blend preset to the RHI attachment state; Opaque leaves blending disabled. */
inline Lumen::RHI::FRHIBlendAttachmentState ToRHIBlend ( const Lumen::ERenderBlendMode InMode ) noexcept
{
    using namespace Lumen;
    RHI::FRHIBlendAttachmentState State;
    switch ( InMode )
    {
    case ERenderBlendMode::PremultipliedAlpha:
        State.bEnabled         = true;
        State.SourceColor      = RHI::ERHIBlendFactor::One;
        State.DestinationColor = RHI::ERHIBlendFactor::InverseSourceAlpha;
        State.SourceAlpha      = RHI::ERHIBlendFactor::One;
        State.DestinationAlpha = RHI::ERHIBlendFactor::InverseSourceAlpha;
        break;
    case ERenderBlendMode::Additive:
        State.bEnabled         = true;
        State.SourceColor      = RHI::ERHIBlendFactor::One;
        State.DestinationColor = RHI::ERHIBlendFactor::One;
        State.SourceAlpha      = RHI::ERHIBlendFactor::One;
        State.DestinationAlpha = RHI::ERHIBlendFactor::One;
        break;
    case ERenderBlendMode::Opaque:
    default:
        break;
    }
    return State;
}

} // namespace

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
    /**
     * INFO: Convert shader descriptor to RHI shader descriptor.
     */

    RHI::FRHIShaderDesc Desc;
    Desc.Stage                          = ToRHIShaderStage( InDesc.Stage );
    Desc.Format                         = ToRHIShaderFormat( InDesc.Format );
    Desc.EntryPoint                     = InDesc.EntryPoint;
    Desc.Bytecode                       = InDesc.Bytecode;
    Desc.Reflection.InlineConstantBytes = static_cast<UInt32>( InDesc.InlineConstantBytes );

    /**
     * INFO: Add binding to shader descriptor if stage is pixel.
     */

    if ( InDesc.Stage == ERenderShaderStage::Pixel )
    {
        Desc.Reflection.Bindings.push_back(
            { .Slot = 0U, .Kind = ToRHIBindingKind( InDesc.BindingKind ), .Stages = RHI::ERHIShaderStage::Pixel } );
    }

    /**
     * INFO: Create shader from RHI shader descriptor.
     */

    LUMEN_EXPECT( Created, Device->CreateShader( Desc ) );

    return MakeShared<FRenderShaderObject>( FRenderShaderObject{ Created } );
}

/* */

Lumen::TRenderExtensionExpected<Lumen::FRenderSamplerRef>
Lumen::FRenderFeatureHost::CreateSampler ( const FRenderSamplerDesc &InDesc ) noexcept
{
    /**
     * INFO: Convert sampler descriptor to RHI sampler descriptor.
     */

    RHI::FRHISamplerDesc Desc;
    Desc.MinFilter = ToRHIFilter( InDesc.MinFilter );
    Desc.MagFilter = ToRHIFilter( InDesc.MagFilter );
    Desc.MipFilter = ToRHIFilter( InDesc.MipFilter );
    Desc.AddressU  = ToRHIAddress( InDesc.AddressU );
    Desc.AddressV  = ToRHIAddress( InDesc.AddressV );
    Desc.AddressW  = ToRHIAddress( InDesc.AddressW );

    /**
     * INFO: Create sampler from RHI sampler descriptor.
     */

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
    Algo::ForEach( InDesc.Entries, [&Desc] ( const FRenderBindingLayoutDesc::FEntry &Entry )
    {
        RHI::FRHIBindingLayoutEntry EntryDesc = {
            .Slot   = Entry.Slot,
            .Type   = ToRHIBindingType( Entry.Type ),
            .Stages = ToRHIShaderStage( Entry.Stages ),
        };

        Desc.Entries.push_back( EntryDesc );
    } );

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
        Desc.InlineConstants.push_back(
            { .Offset = Range.Offset, .Size = Range.Size, .Stages = ToRHIShaderStage( Range.Stages ) } );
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

    /**
     * INFO: Convert graphics pipeline descriptor to RHI graphics pipeline descriptor.
     */

    RHI::FRHIGraphicsPipelineDesc Desc;
    Desc.VertexShader = Vertex->Shader;
    Desc.PixelShader  = Pixel->Shader;
    Desc.Layout       = Layout->Layout;
    Desc.Topology     = ToRHITopology( InDesc.Topology );

    Algo::ForEach( InDesc.ColorFormats, [&Desc] ( const ERenderFormat Format )
    {
        Desc.ColorFormats.push_back( ToRHIFormat( Format ) );
    } );

    /**
     * INFO: Extension pipelines draw screen-space geometry of unspecified winding: culling stays off.
     */

    Desc.Rasterizer.Cull = RHI::ERHICullMode::None;

    /**
     * INFO: One blend state per color attachment, so every attachment shares the requested preset.
     */

    Desc.Blend.Attachments.assign( InDesc.ColorFormats.size(), ToRHIBlend( InDesc.Blend ) );

    /**
     * INFO: A non-empty attribute list describes the single interleaved vertex buffer at slot zero.
     */

    if ( not InDesc.VertexAttributes.empty() )
    {
        if ( InDesc.VertexStride == 0U ) [[unlikely]]
        {
            return MakeUnexpected( FRenderExtensionError{ .Code    = ERenderExtensionErrorCode::InvalidDesc,
                                                          .Message = "Vertex attributes require a nonzero vertex stride." } );
        }
        Desc.VertexLayout.Buffers.push_back(
            { .Slot = 0U, .Stride = InDesc.VertexStride, .Rate = RHI::ERHIVertexInputRate::Vertex } );
        Algo::ForEach( InDesc.VertexAttributes, [&Desc] ( const FRenderVertexAttribute &Attribute )
        {
            Desc.VertexLayout.Attributes.push_back( { .Location   = Attribute.Location,
                                                      .BufferSlot = 0U,
                                                      .Format     = ToRHIFormat( Attribute.Format ),
                                                      .Offset     = Attribute.Offset } );
        } );
    }
    if ( InDesc.bDynamicScissor )
    {
        Desc.DynamicStates = Desc.DynamicStates | RHI::ERHIDynamicState::Scissor;
    }

    /**
     * INFO: Create graphics pipeline from RHI graphics pipeline descriptor.
     */

    LUMEN_EXPECT( Created, Device->CreateGraphicsPipeline( Desc ) );

    return MakeShared<FRenderPipelineObject>( FRenderPipelineObject{ Created, Layout->Layout->GetDesc().BindingLayouts.size() } );
}

/* */

Lumen::TRenderExtensionExpected<Lumen::FRenderBufferRef>
Lumen::FRenderFeatureHost::CreateBuffer ( const FRenderBufferDesc &InDesc ) noexcept
{
    if ( InDesc.Size == 0ULL or InDesc.Usage == ERenderBufferUsage::None ) [[unlikely]]
    {
        return MakeUnexpected( FRenderExtensionError{ .Code    = ERenderExtensionErrorCode::InvalidDesc,
                                                      .Message = "A buffer needs a nonzero size and at least one usage." } );
    }

    /**
     * INFO: Buffers live in CPU-visible memory so a feature rewrites them every frame without staging copies.
     */

    RHI::FRHIBufferDesc Desc;
    Desc.Size         = InDesc.Size;
    Desc.MemoryClass  = RHI::ERHIMemoryClass::Upload;
    Desc.InitialState = RHI::ERHIResourceState::Common;
    Desc.Usage        = RHI::ERHIResourceUsage::CopyDestination;
    if ( HasAnyFlags( InDesc.Usage, ERenderBufferUsage::Vertex ) )
    {
        Desc.Usage = Desc.Usage | RHI::ERHIResourceUsage::VertexBuffer;
    }
    if ( HasAnyFlags( InDesc.Usage, ERenderBufferUsage::Index ) )
    {
        Desc.Usage = Desc.Usage | RHI::ERHIResourceUsage::IndexBuffer;
    }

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
     * INFO: Create texture from RHI texture descriptor.
     */

    RHI::FRHITextureDesc Desc;
    Desc.Extent = { InDesc.Extent.Width, InDesc.Extent.Height, InDesc.Extent.Depth };
    Desc.Format = ToRHIFormat( InDesc.Format );
    Desc.Usage =
        RHI::ERHIResourceUsage::RenderTarget | RHI::ERHIResourceUsage::ShaderResource | RHI::ERHIResourceUsage::CopyDestination;
    Desc.InitialState = RHI::ERHIResourceState::Common;

    /**
     * INFO: Create texture from RHI texture descriptor.
     */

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
