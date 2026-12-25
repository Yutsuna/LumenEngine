/**
 * @file RenderRHIConversion.cpp
 * @brief Implements the translation of the neutral renderer values.
 */

#include <Renderer/Backend/RenderRHIConversion.hpp>

#include <Algo/Any.hpp>
#include <Core/EnumFlags.hpp>
#include <Meta/Reflection.hpp>
#include <RHI/Device/IRHIDevice.hpp>
#include <RHI/Shaders/RHIShaderDesc.hpp>
#include <String/StringUtils.hpp>

#include <format>
#include <utility>

/**
 * Private
 */

namespace
{

/** @brief The error of a value outside its enumeration, or without an equivalent: it names the type and the value. */
template <typename EValue> [[nodiscard]] Lumen::TUnexpected<Lumen::RHI::FRHIError> UnknownValue ( const EValue InValue ) noexcept
{
    Lumen::FString Message( Lumen::Meta::TypeName<EValue>() );
    Message += " value ";
    Message += Lumen::ToString( static_cast<Lumen::UInt64>( InValue ) );
    Message += " has no RHI equivalent.";
    return Lumen::MakeUnexpected( Lumen::RHI::MakeRHIInvalidArgument( Lumen::RHI::ERHIErrorCondition::None, Message ) );
}

/* */

[[nodiscard]] Lumen::TUnexpected<Lumen::RHI::FRHIError> InvalidPipelineState ( const Lumen::FStringView InMessage ) noexcept
{
    return Lumen::MakeUnexpected( Lumen::RHI::MakeRHIInvalidArgument( Lumen::RHI::ERHIErrorCondition::Pipeline, InMessage ) );
}

/* */

/** @brief The channel bits of the RHI: red, green, blue and alpha from the lowest up. */
[[nodiscard]] Lumen::TRHIConversion<Lumen::UInt8> ToRHIWriteMask ( const Lumen::ERenderColorWrite InMask ) noexcept
{
    using Lumen::ERenderColorWrite;

    if ( Lumen::HasAnyFlags( InMask, ~ERenderColorWrite::All ) ) [[unlikely]]
    {
        return UnknownValue( InMask );
    }
    Lumen::UInt32 Mask = 0U;
    Mask |= Lumen::HasAnyFlags( InMask, ERenderColorWrite::Red ) ? 1U << 0U : 0U;
    Mask |= Lumen::HasAnyFlags( InMask, ERenderColorWrite::Green ) ? 1U << 1U : 0U;
    Mask |= Lumen::HasAnyFlags( InMask, ERenderColorWrite::Blue ) ? 1U << 2U : 0U;
    Mask |= Lumen::HasAnyFlags( InMask, ERenderColorWrite::Alpha ) ? 1U << 3U : 0U;
    return static_cast<Lumen::UInt8>( Mask );
}

/* */

/** @brief One buffer per rate in use, each with the stride of its rate. */
[[nodiscard]] Lumen::TRHIConversion<Lumen::RHI::FRHIVertexLayout>
MakeVertexLayout ( const Lumen::FRenderGraphicsPipelineDesc &InDesc ) noexcept
{
    using namespace Lumen;

    RHI::FRHIVertexLayout Layout;
    for ( const FRenderVertexAttribute &Attribute : InDesc.VertexAttributes )
    {
        LUMEN_EXPECT( Format, ToRHI( Attribute.Format ) );
        LUMEN_EXPECT( Rate, ToRHI( Attribute.Rate ) );
        LUMEN_EXPECT( Slot, GetVertexBufferSlot( Attribute.Rate ) );
        Layout.Attributes.push_back(
            { .Location = Attribute.Location, .BufferSlot = Slot, .Format = Format, .Offset = Attribute.Offset } );

        const Bool bHasBuffer =
            Algo::AnyOf( Layout.Buffers, [Slot] ( const RHI::FRHIVertexBufferLayout &InBuffer ) noexcept -> Bool
        {
            return InBuffer.Slot == Slot;
        } );
        if ( bHasBuffer )
        {
            continue;
        }

        const Bool bInstance = Attribute.Rate == ERenderVertexInputRate::Instance;
        const UInt32 Stride  = bInstance ? InDesc.InstanceStride : InDesc.VertexStride;
        if ( Stride == 0U ) [[unlikely]]
        {
            return InvalidPipelineState( bInstance ? "Instance attributes require a nonzero instance stride."
                                                   : "Vertex attributes require a nonzero vertex stride." );
        }
        Layout.Buffers.push_back( { .Slot = Slot, .Stride = Stride, .Rate = Rate } );
    }
    return Layout;
}

} // namespace

/**
 * Public
 */

Lumen::TRHIConversion<Lumen::RHI::ERHIFormat> Lumen::ToRHI ( const ERenderFormat InFormat ) noexcept
{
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
    case ERenderFormat::D16Unorm:
        return RHI::ERHIFormat::D16Unorm;
    case ERenderFormat::D32Float:
        return RHI::ERHIFormat::D32Float;
    case ERenderFormat::Unknown:
        break;
    }
    return UnknownValue( InFormat );
}

/* */

Lumen::TRHIConversion<Lumen::RHI::ERHIShaderFormat> Lumen::ToRHI ( const ERenderShaderFormat InFormat ) noexcept
{
    switch ( InFormat )
    {
    case ERenderShaderFormat::Null:
        return RHI::ERHIShaderFormat::Null;
    case ERenderShaderFormat::Source:
        return RHI::ERHIShaderFormat::Source;
    case ERenderShaderFormat::Bytecode:
        return RHI::ERHIShaderFormat::PortableBytecode;
    }
    return UnknownValue( InFormat );
}

/* */

Lumen::TRHIConversion<Lumen::RHI::ERHIShaderStage> Lumen::ToRHI ( const ERenderShaderStage InStage ) noexcept
{
    switch ( InStage )
    {
    case ERenderShaderStage::Vertex:
        return RHI::ERHIShaderStage::Vertex;
    case ERenderShaderStage::Pixel:
        return RHI::ERHIShaderStage::Pixel;
    case ERenderShaderStage::AllGraphics:
        return RHI::ERHIShaderStage::AllGraphics;
    case ERenderShaderStage::Compute:
        return RHI::ERHIShaderStage::Compute;
    }
    return UnknownValue( InStage );
}

/* */

Lumen::TRHIConversion<Lumen::RHI::ERHIShaderBindingKind> Lumen::ToRHI ( const ERenderShaderBindingKind InKind ) noexcept
{
    switch ( InKind )
    {
    case ERenderShaderBindingKind::ConstantBuffer:
        return RHI::ERHIShaderBindingKind::ConstantBuffer;
    }
    return UnknownValue( InKind );
}

/* */

Lumen::TRHIConversion<Lumen::RHI::ERHIBindingType> Lumen::ToRHI ( const ERenderBindingType InType ) noexcept
{
    switch ( InType )
    {
    case ERenderBindingType::CombinedTextureSampler:
        return RHI::ERHIBindingType::CombinedTextureSampler;
    }
    return UnknownValue( InType );
}

/* */

Lumen::TRHIConversion<Lumen::RHI::ERHIResourceState> Lumen::ToRHI ( const ERenderResourceState InState ) noexcept
{
    switch ( InState )
    {
    case ERenderResourceState::Undefined:
        return RHI::ERHIResourceState::Undefined;
    case ERenderResourceState::Common:
        return RHI::ERHIResourceState::Common;
    case ERenderResourceState::ShaderResource:
        return RHI::ERHIResourceState::ShaderResource;
    case ERenderResourceState::RenderTarget:
        return RHI::ERHIResourceState::RenderTarget;
    case ERenderResourceState::DepthWrite:
        return RHI::ERHIResourceState::DepthWrite;
    case ERenderResourceState::DepthRead:
        return RHI::ERHIResourceState::DepthRead;
    case ERenderResourceState::Present:
        return RHI::ERHIResourceState::Present;
    }
    return UnknownValue( InState );
}

/* */

Lumen::TRHIConversion<Lumen::RHI::ERHIRenderingLoadOp> Lumen::ToRHI ( const ERenderLoadOp InLoadOp ) noexcept
{
    switch ( InLoadOp )
    {
    case ERenderLoadOp::DontCare:
        return RHI::ERHIRenderingLoadOp::DontCare;
    case ERenderLoadOp::Clear:
        return RHI::ERHIRenderingLoadOp::Clear;
    case ERenderLoadOp::Load:
        return RHI::ERHIRenderingLoadOp::Load;
    }
    return UnknownValue( InLoadOp );
}

/* */

Lumen::TRHIConversion<Lumen::RHI::ERHIRenderingStoreOp> Lumen::ToRHI ( const ERenderStoreOp InStoreOp ) noexcept
{
    switch ( InStoreOp )
    {
    case ERenderStoreOp::Store:
        return RHI::ERHIRenderingStoreOp::Store;
    case ERenderStoreOp::DontCare:
        return RHI::ERHIRenderingStoreOp::DontCare;
    }
    return UnknownValue( InStoreOp );
}

/* */

Lumen::TRHIConversion<Lumen::RHI::ERHISamplerFilter> Lumen::ToRHI ( const ERenderFilter InFilter ) noexcept
{
    switch ( InFilter )
    {
    case ERenderFilter::Nearest:
        return RHI::ERHISamplerFilter::Nearest;
    case ERenderFilter::Linear:
        return RHI::ERHISamplerFilter::Linear;
    }
    return UnknownValue( InFilter );
}

/* */

Lumen::TRHIConversion<Lumen::RHI::ERHISamplerAddressMode> Lumen::ToRHI ( const ERenderAddressMode InMode ) noexcept
{
    switch ( InMode )
    {
    case ERenderAddressMode::Repeat:
        return RHI::ERHISamplerAddressMode::Repeat;
    case ERenderAddressMode::MirroredRepeat:
        return RHI::ERHISamplerAddressMode::MirroredRepeat;
    case ERenderAddressMode::ClampToEdge:
        return RHI::ERHISamplerAddressMode::ClampToEdge;
    case ERenderAddressMode::ClampToBorder:
        return RHI::ERHISamplerAddressMode::ClampToBorder;
    }
    return UnknownValue( InMode );
}

/* */

Lumen::TRHIConversion<Lumen::RHI::ERHICompareFunction> Lumen::ToRHI ( const ERenderCompareFunction InFunction ) noexcept
{
    switch ( InFunction )
    {
    case ERenderCompareFunction::Never:
        return RHI::ERHICompareFunction::Never;
    case ERenderCompareFunction::Less:
        return RHI::ERHICompareFunction::Less;
    case ERenderCompareFunction::Equal:
        return RHI::ERHICompareFunction::Equal;
    case ERenderCompareFunction::LessEqual:
        return RHI::ERHICompareFunction::LessEqual;
    case ERenderCompareFunction::Greater:
        return RHI::ERHICompareFunction::Greater;
    case ERenderCompareFunction::NotEqual:
        return RHI::ERHICompareFunction::NotEqual;
    case ERenderCompareFunction::GreaterEqual:
        return RHI::ERHICompareFunction::GreaterEqual;
    case ERenderCompareFunction::Always:
        return RHI::ERHICompareFunction::Always;
    }
    return UnknownValue( InFunction );
}

/* */

Lumen::TRHIConversion<Lumen::RHI::ERHIPrimitiveTopology> Lumen::ToRHI ( const ERenderPrimitiveTopology InTopology ) noexcept
{
    switch ( InTopology )
    {
    case ERenderPrimitiveTopology::PointList:
        return RHI::ERHIPrimitiveTopology::PointList;
    case ERenderPrimitiveTopology::LineList:
        return RHI::ERHIPrimitiveTopology::LineList;
    case ERenderPrimitiveTopology::LineStrip:
        return RHI::ERHIPrimitiveTopology::LineStrip;
    case ERenderPrimitiveTopology::TriangleList:
        return RHI::ERHIPrimitiveTopology::TriangleList;
    case ERenderPrimitiveTopology::TriangleStrip:
        return RHI::ERHIPrimitiveTopology::TriangleStrip;
    }
    return UnknownValue( InTopology );
}

/* */

Lumen::TRHIConversion<Lumen::RHI::ERHIFillMode> Lumen::ToRHI ( const ERenderFillMode InFill ) noexcept
{
    switch ( InFill )
    {
    case ERenderFillMode::Solid:
        return RHI::ERHIFillMode::Solid;
    case ERenderFillMode::Wireframe:
        return RHI::ERHIFillMode::Wireframe;
    case ERenderFillMode::Point:
        return RHI::ERHIFillMode::Point;
    }
    return UnknownValue( InFill );
}

/* */

Lumen::TRHIConversion<Lumen::RHI::ERHICullMode> Lumen::ToRHI ( const ERenderCullMode InCull ) noexcept
{
    switch ( InCull )
    {
    case ERenderCullMode::None:
        return RHI::ERHICullMode::None;
    case ERenderCullMode::Front:
        return RHI::ERHICullMode::Front;
    case ERenderCullMode::Back:
        return RHI::ERHICullMode::Back;
    }
    return UnknownValue( InCull );
}

/* */

Lumen::TRHIConversion<Lumen::RHI::ERHIFrontFace> Lumen::ToRHI ( const ERenderFrontFace InFrontFace ) noexcept
{
    switch ( InFrontFace )
    {
    case ERenderFrontFace::CounterClockwise:
        return RHI::ERHIFrontFace::CounterClockwise;
    case ERenderFrontFace::Clockwise:
        return RHI::ERHIFrontFace::Clockwise;
    }
    return UnknownValue( InFrontFace );
}

/* */

Lumen::TRHIConversion<Lumen::RHI::ERHIBlendFactor> Lumen::ToRHI ( const ERenderBlendFactor InFactor ) noexcept
{
    switch ( InFactor )
    {
    case ERenderBlendFactor::Zero:
        return RHI::ERHIBlendFactor::Zero;
    case ERenderBlendFactor::One:
        return RHI::ERHIBlendFactor::One;
    case ERenderBlendFactor::SourceAlpha:
        return RHI::ERHIBlendFactor::SourceAlpha;
    case ERenderBlendFactor::InverseSourceAlpha:
        return RHI::ERHIBlendFactor::InverseSourceAlpha;
    case ERenderBlendFactor::DestinationColor:
        return RHI::ERHIBlendFactor::DestinationColor;
    case ERenderBlendFactor::InverseDestinationColor:
        return RHI::ERHIBlendFactor::InverseDestinationColor;
    }
    return UnknownValue( InFactor );
}

/* */

Lumen::TRHIConversion<Lumen::RHI::ERHIBlendOp> Lumen::ToRHI ( const ERenderBlendOp InOp ) noexcept
{
    switch ( InOp )
    {
    case ERenderBlendOp::Add:
        return RHI::ERHIBlendOp::Add;
    case ERenderBlendOp::Subtract:
        return RHI::ERHIBlendOp::Subtract;
    case ERenderBlendOp::ReverseSubtract:
        return RHI::ERHIBlendOp::ReverseSubtract;
    case ERenderBlendOp::Min:
        return RHI::ERHIBlendOp::Min;
    case ERenderBlendOp::Max:
        return RHI::ERHIBlendOp::Max;
    }
    return UnknownValue( InOp );
}

/* */

Lumen::TRHIConversion<Lumen::RHI::ERHIVertexInputRate> Lumen::ToRHI ( const ERenderVertexInputRate InRate ) noexcept
{
    switch ( InRate )
    {
    case ERenderVertexInputRate::Vertex:
        return RHI::ERHIVertexInputRate::Vertex;
    case ERenderVertexInputRate::Instance:
        return RHI::ERHIVertexInputRate::Instance;
    }
    return UnknownValue( InRate );
}

/* */

Lumen::TRHIConversion<Lumen::RHI::ERHIResourceUsage> Lumen::ToRHI ( const ERenderBufferUsage InUsage ) noexcept
{
    constexpr ERenderBufferUsage Known = ERenderBufferUsage::Vertex | ERenderBufferUsage::Index;
    if ( InUsage == ERenderBufferUsage::None or HasAnyFlags( InUsage, ~Known ) ) [[unlikely]]
    {
        return UnknownValue( InUsage );
    }

    RHI::ERHIResourceUsage Usage = RHI::ERHIResourceUsage::None;
    if ( HasAnyFlags( InUsage, ERenderBufferUsage::Vertex ) )
    {
        Usage |= RHI::ERHIResourceUsage::VertexBuffer;
    }
    if ( HasAnyFlags( InUsage, ERenderBufferUsage::Index ) )
    {
        Usage |= RHI::ERHIResourceUsage::IndexBuffer;
    }
    return Usage;
}

/* */

Lumen::TRHIConversion<Lumen::RHI::FRHISamplerDesc> Lumen::ToRHI ( const FRenderSamplerDesc &InDesc ) noexcept
{
    RHI::FRHISamplerDesc Desc;
    LUMEN_EXPECT_INTO( Desc.MinFilter, ToRHI( InDesc.MinFilter ) );
    LUMEN_EXPECT_INTO( Desc.MagFilter, ToRHI( InDesc.MagFilter ) );
    LUMEN_EXPECT_INTO( Desc.MipFilter, ToRHI( InDesc.MipFilter ) );
    LUMEN_EXPECT_INTO( Desc.AddressU, ToRHI( InDesc.AddressU ) );
    LUMEN_EXPECT_INTO( Desc.AddressV, ToRHI( InDesc.AddressV ) );
    LUMEN_EXPECT_INTO( Desc.AddressW, ToRHI( InDesc.AddressW ) );
    if ( InDesc.Compare )
    {
        LUMEN_EXPECT( Compare, ToRHI( *InDesc.Compare ) );
        Desc.CompareFunction.Emplace( Compare );
    }
    return Desc;
}

/* */

Lumen::TRHIConversion<Lumen::RHI::FRHIRasterizerState> Lumen::ToRHI ( const FRenderRasterizerState &InState ) noexcept
{
    RHI::FRHIRasterizerState State;
    LUMEN_EXPECT_INTO( State.Fill, ToRHI( InState.Fill ) );
    LUMEN_EXPECT_INTO( State.Cull, ToRHI( InState.Cull ) );
    LUMEN_EXPECT_INTO( State.FrontFace, ToRHI( InState.FrontFace ) );
    State.bDepthClip        = InState.bDepthClip;
    State.DepthBiasConstant = InState.DepthBiasConstant;
    State.DepthBiasSlope    = InState.DepthBiasSlope;
    return State;
}

/* */

Lumen::TRHIConversion<Lumen::RHI::FRHIBlendAttachmentState> Lumen::ToRHI ( const FRenderBlendState &InState ) noexcept
{
    RHI::FRHIBlendAttachmentState State;
    State.bEnabled = InState.bEnabled;
    LUMEN_EXPECT_INTO( State.SourceColor, ToRHI( InState.SourceColor ) );
    LUMEN_EXPECT_INTO( State.DestinationColor, ToRHI( InState.DestinationColor ) );
    LUMEN_EXPECT_INTO( State.ColorOp, ToRHI( InState.ColorOp ) );
    LUMEN_EXPECT_INTO( State.SourceAlpha, ToRHI( InState.SourceAlpha ) );
    LUMEN_EXPECT_INTO( State.DestinationAlpha, ToRHI( InState.DestinationAlpha ) );
    LUMEN_EXPECT_INTO( State.AlphaOp, ToRHI( InState.AlphaOp ) );
    LUMEN_EXPECT_INTO( State.WriteMask, ToRHIWriteMask( InState.WriteMask ) );
    return State;
}

/* */

Lumen::TRHIConversion<Lumen::RHI::FRHIDepthStencilState> Lumen::ToRHI ( const FRenderDepthState &InState ) noexcept
{
    /**
     * INFO: A device ignores both cases without a word: it tests nothing without an attachment, and writes nothing
     *       without the test.
     */

    if ( InState.bTest and InState.Format == ERenderFormat::Unknown ) [[unlikely]]
    {
        return InvalidPipelineState( "A depth test needs the format of a depth attachment." );
    }
    if ( InState.bWrite and not InState.bTest ) [[unlikely]]
    {
        return InvalidPipelineState(
            "Depth is written by the pixels that pass the depth test: enable it, with Always if needed." );
    }

    RHI::FRHIDepthStencilState State;
    State.bDepthTest  = InState.bTest;
    State.bDepthWrite = InState.bWrite;
    LUMEN_EXPECT_INTO( State.DepthCompare, ToRHI( InState.Compare ) );
    return State;
}

/* */

Lumen::TRHIConversion<Lumen::UInt32> Lumen::GetVertexBufferSlot ( const ERenderVertexInputRate InRate ) noexcept
{
    switch ( InRate )
    {
    case ERenderVertexInputRate::Vertex:
        return 0U;
    case ERenderVertexInputRate::Instance:
        return 1U;
    }
    return UnknownValue( InRate );
}

/* */

Lumen::TRHIConversion<Lumen::RHI::FRHIGraphicsPipelineDesc>
Lumen::MakeRHIPipelineState ( const FRenderGraphicsPipelineDesc &InDesc ) noexcept
{
    RHI::FRHIGraphicsPipelineDesc Desc;
    LUMEN_EXPECT_INTO( Desc.Topology, ToRHI( InDesc.Topology ) );
    LUMEN_EXPECT_INTO( Desc.VertexLayout, MakeVertexLayout( InDesc ) );
    LUMEN_EXPECT_INTO( Desc.Rasterizer, ToRHI( InDesc.Rasterizer ) );
    LUMEN_EXPECT_INTO( Desc.DepthStencil, ToRHI( InDesc.Depth ) );
    if ( InDesc.Depth.Format != ERenderFormat::Unknown )
    {
        LUMEN_EXPECT_INTO( Desc.DepthStencilFormat, ToRHI( InDesc.Depth.Format ) );
    }

    LUMEN_EXPECT( Blend, ToRHI( InDesc.Blend ) );
    for ( const ERenderFormat ColorFormat : InDesc.ColorFormats )
    {
        LUMEN_EXPECT( Format, ToRHI( ColorFormat ) );
        Desc.ColorFormats.push_back( Format );
        Desc.Blend.Attachments.push_back( Blend );
    }

    if ( InDesc.bDynamicScissor )
    {
        Desc.DynamicStates = RHI::ERHIDynamicState::Scissor;
    }
    return Desc;
}

/* */

Lumen::TRHIConversion<Lumen::TSharedRef<Lumen::RHI::IRHIShader>>
Lumen::CreateRHIShader ( RHI::IRHIDevice &InDevice, const FRenderShaderDesc &InDesc ) noexcept
{
    RHI::FRHIShaderDesc Desc;
    Desc.Bytecode   = InDesc.Bytecode;
    Desc.EntryPoint = InDesc.EntryPoint;
    LUMEN_EXPECT_INTO( Desc.Stage, ToRHI( InDesc.Stage ) );
    LUMEN_EXPECT_INTO( Desc.Format, ToRHI( InDesc.Format ) );
    Desc.Reflection.InlineConstantBytes = static_cast<UInt32>( InDesc.InlineConstantBytes );

    LUMEN_EXPECT( BindingKind, ToRHI( InDesc.BindingKind ) );
    if ( InDesc.Stage == ERenderShaderStage::Pixel )
    {
        Desc.Reflection.Bindings.push_back( { .Slot = 0U, .Kind = BindingKind, .Stages = Desc.Stage } );
    }
    return InDevice.CreateShader( Desc );
}

/* */

Lumen::TRHIConversion<Lumen::FRHIGraphicsStages> Lumen::CreateRHIGraphicsStages ( RHI::IRHIDevice &InDevice,
                                                                                  const FRenderShaderSet &InShaders ) noexcept
{
    LUMEN_EXPECT( Vertex, CreateRHIShader( InDevice, { .Stage               = ERenderShaderStage::Vertex,
                                                       .Format              = InShaders.Format,
                                                       .EntryPoint          = InShaders.VertexEntryPoint,
                                                       .Bytecode            = InShaders.VertexBytecode,
                                                       .InlineConstantBytes = InShaders.InlineConstantBytes } ) );
    LUMEN_EXPECT( Pixel, CreateRHIShader( InDevice, { .Stage               = ERenderShaderStage::Pixel,
                                                      .Format              = InShaders.Format,
                                                      .EntryPoint          = InShaders.PixelEntryPoint,
                                                      .Bytecode            = InShaders.PixelBytecode,
                                                      .InlineConstantBytes = InShaders.InlineConstantBytes } ) );
    return FRHIGraphicsStages{ .Vertex = std::move( Vertex ), .Pixel = std::move( Pixel ) };
}

/* */

Lumen::TRHIConversion<void> Lumen::CheckShaderSupport ( const RHI::IRHIDevice &InDevice,
                                                        const ERenderShaderFormat InFormat,
                                                        const USize InInlineConstantBytes,
                                                        const FStringView InSubject ) noexcept
{
    LUMEN_EXPECT( ShaderFormat, ToRHI( InFormat ) );
    if ( not InDevice.GetCapabilities().Supports( ShaderFormat ) ) [[unlikely]]
    {
        return MakeUnexpected( RHI::MakeRHIUnsupported(
            RHI::ERHIErrorCondition::Capability,
            std::format( "Active RHI device does not support the shader format of the {}.", InSubject ) ) );
    }
    if ( InDevice.GetLimits().MaxInlineConstantBytes < InInlineConstantBytes ) [[unlikely]]
    {
        return MakeUnexpected(
            RHI::MakeRHIUnsupported( RHI::ERHIErrorCondition::Capability,
                                     std::format( "Active RHI device cannot hold the {} inline constant bytes of the {}.",
                                                  InInlineConstantBytes, InSubject ) ) );
    }
    return {};
}
