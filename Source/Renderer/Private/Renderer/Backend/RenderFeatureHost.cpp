/**
 * @file RenderFeatureHost.cpp
 * @brief Neutral-to-RHI adapter implementation.
 */

#include <Renderer/Backend/RenderBackendError.hpp>
#include <Renderer/Backend/RenderFeatureHost.hpp>
#include <Renderer/Backend/RenderFrameBuilderAdapter.hpp>
#include <Renderer/Execution/RenderFrameBuilder.hpp>

#include <RHI/Pipelines/RHIGraphicsPipelineDesc.hpp>
#include <RHI/Pipelines/RHIPrimitiveTopology.hpp>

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
    case ERenderFormat::RGBA8Unorm:
        return RHI::ERHIFormat::RGBA8Unorm;
    case ERenderFormat::RGBA16Float:
        return RHI::ERHIFormat::RGBA16Float;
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

    TExpected<TSharedRef<RHI::IRHIShader>, RHI::FRHIError> Result = Device->CreateShader( Desc );

    if ( not Result )
    {
        return MakeUnexpected( FeatureError( Result.Error().Message ) );
    }

    return MakeShared<FRenderShaderObject>( FRenderShaderObject{ *Result } );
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

    TExpected<TSharedRef<RHI::IRHISampler>, RHI::FRHIError> Result = Device->CreateSampler( Desc );
    if ( not Result )
    {
        return MakeUnexpected( FeatureError( Result.Error().Message ) );
    }

    return MakeShared<FRenderSamplerObject>( FRenderSamplerObject{ *Result } );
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

    TExpected<TSharedRef<RHI::IRHIBindingLayout>, RHI::FRHIError> Result = Device->CreateBindingLayout( Desc );
    if ( not Result )
    {
        return MakeUnexpected( FeatureError( Result.Error().Message ) );
    }

    return MakeShared<FRenderBindingLayoutObject>( FRenderBindingLayoutObject{ *Result } );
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
            return MakeUnexpected( FeatureError( "Invalid binding layout in pipeline layout." ) );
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

    TExpected<TSharedRef<RHI::IRHIPipelineLayout>, RHI::FRHIError> Result = Device->CreatePipelineLayout( Desc );
    if ( not Result )
    {
        return MakeUnexpected( FeatureError( Result.Error().Message ) );
    }

    return MakeShared<FRenderPipelineLayoutObject>( FRenderPipelineLayoutObject{ *Result } );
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
        return MakeUnexpected( FeatureError( "Invalid pipeline descriptor." ) );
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
     * INFO: Create graphics pipeline from RHI graphics pipeline descriptor.
     */

    TExpected<TSharedRef<RHI::IRHIPipeline>, RHI::FRHIError> Result = Device->CreateGraphicsPipeline( Desc );
    if ( not Result )
    {
        return MakeUnexpected( FeatureError( Result.Error().Message ) );
    }

    return MakeShared<FRenderPipelineObject>( FRenderPipelineObject{ *Result } );
}

Lumen::TRenderExtensionExpected<Lumen::FRenderTextureRef>
Lumen::FRenderFeatureHost::CreateTexture ( const FRenderTextureDesc &InDesc ) noexcept
{
    /**
     * INFO: Create texture from RHI texture descriptor.
     */

    RHI::FRHITextureDesc Desc;
    Desc.Extent       = { InDesc.Extent.Width, InDesc.Extent.Height, InDesc.Extent.Depth };
    Desc.Format       = ToRHIFormat( InDesc.Format );
    Desc.Usage        = RHI::ERHIResourceUsage::RenderTarget | RHI::ERHIResourceUsage::ShaderResource;
    Desc.InitialState = RHI::ERHIResourceState::Common;

    /**
     * INFO: Create texture from RHI texture descriptor.
     */

    TExpected<TSharedRef<RHI::IRHITexture>, RHI::FRHIError> Result = Device->CreateTexture( Desc );
    if ( not Result )
    {
        return MakeUnexpected( FeatureError( Result.Error().Message ) );
    }

    return MakeShared<FRenderTextureObject>( FRenderTextureObject{ *Result } );
}

/* */

Lumen::TRenderExtensionExpected<Lumen::FRenderTextureViewRef>
Lumen::FRenderFeatureHost::CreateTextureView ( const FRenderTextureRef &InTexture ) noexcept
{
    FRenderTextureObject *const Texture = AsOpaque<FRenderTextureObject>( InTexture );
    if ( Texture == nullptr )
    {
        return MakeUnexpected( FeatureError( "Invalid texture in view creation." ) );
    }

    /**
     * INFO: Create texture view from RHI texture view descriptor.
     */

    RHI::FRHITextureViewDesc Desc;
    Desc.Texture = Texture->Texture;

    /**
     * INFO: Create texture view from RHI texture view descriptor.
     */

    TExpected<TSharedRef<RHI::IRHITextureView>, RHI::FRHIError> Result = Device->CreateTextureView( Desc );
    if ( not Result )
    {
        return MakeUnexpected( FeatureError( Result.Error().Message ) );
    }

    return MakeShared<FRenderTextureViewObject>(
        FRenderTextureViewObject{ *Result, StaticCastSharedPtr<FRenderTextureObject>( InTexture ) } );
}

/* */

Lumen::TRenderExtensionExpected<Lumen::FRenderBindingSetRef>
Lumen::FRenderFeatureHost::CreateBindingSet ( const FRenderBindingLayoutRef &InLayout ) noexcept
{
    const FRenderBindingLayoutObject *const Layout = AsOpaque<FRenderBindingLayoutObject>( InLayout );
    if ( Layout == nullptr )
    {
        return MakeUnexpected( FeatureError( "Invalid binding layout in binding set creation." ) );
    }

    /**
     * INFO: Create binding set from RHI binding layout.
     */

    TExpected<TSharedRef<RHI::IRHIBindingSet>, RHI::FRHIError> Result = Device->CreateBindingSet( Layout->Layout );
    if ( not Result )
    {
        return MakeUnexpected( FeatureError( Result.Error().Message ) );
    }

    return MakeShared<FRenderBindingSetObject>( FRenderBindingSetObject{ *Result } );
}

/* */

Lumen::FRenderExtensionExpected Lumen::FRenderFeatureHost::WriteBindingSet ( const FRenderBindingSetRef &InSet,
                                                                             TSpan<const FRenderBindingWrite> InWrites ) noexcept
{
    FRenderBindingSetObject *const SetObject = AsOpaque<FRenderBindingSetObject>( InSet );
    if ( SetObject == nullptr )
    {
        return MakeUnexpected( FeatureError( "Invalid binding set in write." ) );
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
            return MakeUnexpected( FeatureError( "Invalid combined texture/sampler binding." ) );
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

    const RHI::FRHIExpected Result = SetObject->Set->Write( Writes );
    if ( not Result )
    {
        return MakeUnexpected( FeatureError( Result.Error().Message ) );
    }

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
