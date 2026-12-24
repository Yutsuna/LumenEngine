/**
 * @file RenderRHIConversionTests.cpp
 * @brief Checks that every public pipeline value reaches the RHI unchanged, and that no unknown one gets through.
 */

#include <Renderer/Backend/RenderRHIConversion.hpp>

#include <Meta/Reflection.hpp>
#include <Tests/UnitTest.hpp>

namespace Lumen
{

namespace
{

    /** @brief Number no enumeration reaches. */
    constexpr UInt8 UnknownNumber = 0xF7U;

    /** @brief A value outside its enumeration is an error that names the type and the number. */
    template <typename EValue> void CheckUnknownIsRefused ()
    {
        const auto Converted = ToRHI( static_cast<EValue>( UnknownNumber ) );
        LUMEN_CHECK_HAS_ERROR( Converted );
        LUMEN_CHECK_TRUE( Converted.Error().Code == RHI::ERHIErrorCode::InvalidArgument );
        LUMEN_CHECK_TRUE( Converted.Error().Message.find( Meta::TypeName<EValue>() ) != FString::npos );
        LUMEN_CHECK_TRUE( Converted.Error().Message.find( "247" ) != FString::npos );
    }

    /** @brief Both layers name a value the same way: each public enumerator must give the RHI one of the same name. */
    template <typename EValue> void CheckEveryValue ()
    {
        USize Count = 0ULL;
        Meta::ForEachEnumerator<EValue>( [&Count] ( const FStringView InName, const EValue InValue )
        {
            const auto Converted = ToRHI( InValue );
            LUMEN_CHECK_MSG( Converted.HasValue(), InName );
            LUMEN_CHECK_MSG( Meta::EnumName( *Converted ) == InName, InName );
            ++Count;
        } );
        LUMEN_CHECK_TRUE( Count > 0ULL );
        CheckUnknownIsRefused<EValue>();
    }

} // namespace

LUMEN_TEST( FRenderRHIConversion, EveryPublicValueIsTranslated )
{
    CheckEveryValue<ERenderShaderStage>();
    CheckEveryValue<ERenderShaderBindingKind>();
    CheckEveryValue<ERenderBindingType>();
    CheckEveryValue<ERenderResourceState>();
    CheckEveryValue<ERenderLoadOp>();
    CheckEveryValue<ERenderStoreOp>();
    CheckEveryValue<ERenderFilter>();
    CheckEveryValue<ERenderAddressMode>();
    CheckEveryValue<ERenderCompareFunction>();
    CheckEveryValue<ERenderPrimitiveTopology>();
    CheckEveryValue<ERenderFillMode>();
    CheckEveryValue<ERenderCullMode>();
    CheckEveryValue<ERenderFrontFace>();
    CheckEveryValue<ERenderBlendFactor>();
    CheckEveryValue<ERenderBlendOp>();
    CheckEveryValue<ERenderVertexInputRate>();
}

/* */

LUMEN_TEST( FRenderRHIConversion, EveryFormatButUnknownIsTranslated )
{
    Meta::ForEachEnumerator<ERenderFormat>( [] ( const FStringView InName, const ERenderFormat InFormat )
    {
        const auto Converted = ToRHI( InFormat );
        LUMEN_CHECK_MSG( Converted.HasValue() == ( InFormat != ERenderFormat::Unknown ), InName );
        LUMEN_CHECK_MSG( not Converted or Meta::EnumName( *Converted ) == InName, InName );
    } );
    CheckUnknownIsRefused<ERenderFormat>();
}

/* */

LUMEN_TEST( FRenderRHIConversion, EveryShaderFormatIsTranslated )
{
    LUMEN_CHECK_TRUE( *ToRHI( ERenderShaderFormat::Null ) == RHI::ERHIShaderFormat::Null );
    LUMEN_CHECK_TRUE( *ToRHI( ERenderShaderFormat::Source ) == RHI::ERHIShaderFormat::Source );
    LUMEN_CHECK_TRUE( *ToRHI( ERenderShaderFormat::Bytecode ) == RHI::ERHIShaderFormat::PortableBytecode );
    CheckUnknownIsRefused<ERenderShaderFormat>();
}

/* */

LUMEN_TEST( FRenderRHIConversion, BufferUsagesCombineAndRefuseNone )
{
    LUMEN_CHECK_TRUE( *ToRHI( ERenderBufferUsage::Vertex ) == RHI::ERHIResourceUsage::VertexBuffer );
    LUMEN_CHECK_TRUE( *ToRHI( ERenderBufferUsage::Index ) == RHI::ERHIResourceUsage::IndexBuffer );
    LUMEN_CHECK_TRUE( *ToRHI( ERenderBufferUsage::Vertex | ERenderBufferUsage::Index ) ==
                      ( RHI::ERHIResourceUsage::VertexBuffer | RHI::ERHIResourceUsage::IndexBuffer ) );
    LUMEN_CHECK_HAS_ERROR( ToRHI( ERenderBufferUsage::None ) );
    CheckUnknownIsRefused<ERenderBufferUsage>();
}

/* */

LUMEN_TEST( FRenderRHIConversion, SamplerKeepsItsAddressingAndComparison )
{
    const auto Plain = ToRHI( FRenderSamplerDesc{} );
    LUMEN_CHECK_HAS_VALUE( Plain );
    LUMEN_CHECK_TRUE( Plain->AddressU == RHI::ERHISamplerAddressMode::ClampToEdge );
    LUMEN_CHECK_FALSE( Plain->CompareFunction.HasValue() );

    const auto Shadow =
        ToRHI( FRenderSamplerDesc{ .AddressU = ERenderAddressMode::ClampToBorder,
                                   .AddressV = ERenderAddressMode::Repeat,
                                   .AddressW = ERenderAddressMode::MirroredRepeat,
                                   .Compare  = TOptional<ERenderCompareFunction>( ERenderCompareFunction::GreaterEqual ) } );
    LUMEN_CHECK_HAS_VALUE( Shadow );
    LUMEN_CHECK_TRUE( Shadow->AddressU == RHI::ERHISamplerAddressMode::ClampToBorder );
    LUMEN_CHECK_TRUE( Shadow->AddressV == RHI::ERHISamplerAddressMode::Repeat );
    LUMEN_CHECK_TRUE( Shadow->AddressW == RHI::ERHISamplerAddressMode::MirroredRepeat );
    LUMEN_CHECK_TRUE( Shadow->CompareFunction.HasValue() );
    LUMEN_CHECK_TRUE( *Shadow->CompareFunction == RHI::ERHICompareFunction::GreaterEqual );

    LUMEN_CHECK_HAS_ERROR( ToRHI( FRenderSamplerDesc{
        .Compare = TOptional<ERenderCompareFunction>( static_cast<ERenderCompareFunction>( UnknownNumber ) ) } ) );
}

/* */

LUMEN_TEST( FRenderRHIConversion, RasterizerKeepsEveryField )
{
    const auto State = ToRHI( FRenderRasterizerState{ .Fill              = ERenderFillMode::Wireframe,
                                                      .Cull              = ERenderCullMode::Front,
                                                      .FrontFace         = ERenderFrontFace::Clockwise,
                                                      .bDepthClip        = false,
                                                      .DepthBiasConstant = -2.0F,
                                                      .DepthBiasSlope    = -1.5F } );
    LUMEN_CHECK_HAS_VALUE( State );
    LUMEN_CHECK_TRUE( State->Fill == RHI::ERHIFillMode::Wireframe );
    LUMEN_CHECK_TRUE( State->Cull == RHI::ERHICullMode::Front );
    LUMEN_CHECK_TRUE( State->FrontFace == RHI::ERHIFrontFace::Clockwise );
    LUMEN_CHECK_FALSE( State->bDepthClip );
    LUMEN_CHECK_EQ( State->DepthBiasConstant, -2.0F );
    LUMEN_CHECK_EQ( State->DepthBiasSlope, -1.5F );
}

/* */

LUMEN_TEST( FRenderRHIConversion, BlendKeepsEveryField )
{
    const auto State = ToRHI( FRenderBlendState{ .bEnabled         = true,
                                                 .SourceColor      = ERenderBlendFactor::DestinationColor,
                                                 .DestinationColor = ERenderBlendFactor::SourceAlpha,
                                                 .ColorOp          = ERenderBlendOp::Subtract,
                                                 .SourceAlpha      = ERenderBlendFactor::Zero,
                                                 .DestinationAlpha = ERenderBlendFactor::InverseSourceAlpha,
                                                 .AlphaOp          = ERenderBlendOp::Max,
                                                 .WriteMask        = ERenderColorWrite::Red | ERenderColorWrite::Blue } );
    LUMEN_CHECK_HAS_VALUE( State );
    LUMEN_CHECK_TRUE( State->bEnabled );
    LUMEN_CHECK_TRUE( State->SourceColor == RHI::ERHIBlendFactor::DestinationColor );
    LUMEN_CHECK_TRUE( State->DestinationColor == RHI::ERHIBlendFactor::SourceAlpha );
    LUMEN_CHECK_TRUE( State->ColorOp == RHI::ERHIBlendOp::Subtract );
    LUMEN_CHECK_TRUE( State->SourceAlpha == RHI::ERHIBlendFactor::Zero );
    LUMEN_CHECK_TRUE( State->DestinationAlpha == RHI::ERHIBlendFactor::InverseSourceAlpha );
    LUMEN_CHECK_TRUE( State->AlphaOp == RHI::ERHIBlendOp::Max );
    LUMEN_CHECK_TRUE( State->WriteMask == 0x5U );

    LUMEN_CHECK_TRUE( ToRHI( FRenderBlendState{ .WriteMask = ERenderColorWrite::None } )->WriteMask == 0x0U );
    LUMEN_CHECK_TRUE( ToRHI( FRenderBlendState{ .WriteMask = ERenderColorWrite::Green } )->WriteMask == 0x2U );
    LUMEN_CHECK_TRUE( ToRHI( FRenderBlendState{ .WriteMask = ERenderColorWrite::Alpha } )->WriteMask == 0x8U );
    LUMEN_CHECK_HAS_ERROR( ToRHI( FRenderBlendState{ .WriteMask = static_cast<ERenderColorWrite>( UnknownNumber ) } ) );
}

/* */

LUMEN_TEST( FRenderRHIConversion, DepthTestsThatCannotApplyAreRefused )
{
    const auto State = ToRHI( FRenderDepthState{
        .Format = ERenderFormat::D32Float, .bTest = true, .bWrite = true, .Compare = ERenderCompareFunction::Greater } );
    LUMEN_CHECK_HAS_VALUE( State );
    LUMEN_CHECK_TRUE( State->bDepthTest );
    LUMEN_CHECK_TRUE( State->bDepthWrite );
    LUMEN_CHECK_FALSE( State->bStencilTest );
    LUMEN_CHECK_TRUE( State->DepthCompare == RHI::ERHICompareFunction::Greater );

    LUMEN_CHECK_HAS_ERROR( ToRHI( FRenderDepthState{ .bTest = true } ) );
    LUMEN_CHECK_HAS_ERROR( ToRHI( FRenderDepthState{ .Format = ERenderFormat::D32Float, .bWrite = true } ) );
}

/* */

LUMEN_TEST( FRenderRHIConversion, DefaultPipelineDrawsWithoutDepthNorBlendingNorCulling )
{
    FRenderGraphicsPipelineDesc Desc;
    Desc.ColorFormats = { ERenderFormat::RGBA8Unorm, ERenderFormat::RGBA16Float };

    const auto Pipeline = MakeRHIPipelineState( Desc );
    LUMEN_CHECK_HAS_VALUE( Pipeline );
    LUMEN_CHECK_TRUE( Pipeline->Topology == RHI::ERHIPrimitiveTopology::TriangleList );
    LUMEN_CHECK_TRUE( Pipeline->Rasterizer.Fill == RHI::ERHIFillMode::Solid );
    LUMEN_CHECK_TRUE( Pipeline->Rasterizer.Cull == RHI::ERHICullMode::None );
    LUMEN_CHECK_TRUE( Pipeline->Rasterizer.bDepthClip );
    LUMEN_CHECK_FALSE( Pipeline->DepthStencil.bDepthTest );
    LUMEN_CHECK_FALSE( Pipeline->DepthStencil.bDepthWrite );
    LUMEN_CHECK_TRUE( Pipeline->DepthStencilFormat == RHI::ERHIFormat::Unknown );
    LUMEN_CHECK_TRUE( Pipeline->VertexLayout.Buffers.empty() );
    LUMEN_CHECK_EQ( Pipeline->ColorFormats.size(), 2ULL );
    LUMEN_CHECK_EQ( Pipeline->Blend.Attachments.size(), 2ULL );
    for ( const RHI::FRHIBlendAttachmentState &Attachment : Pipeline->Blend.Attachments )
    {
        LUMEN_CHECK_FALSE( Attachment.bEnabled );
        LUMEN_CHECK_TRUE( Attachment.WriteMask == 0xFU );
    }
}

/* */

LUMEN_TEST( FRenderRHIConversion, EachInputRateReadsItsOwnBuffer )
{
    FRenderGraphicsPipelineDesc Desc;
    Desc.ColorFormats     = { ERenderFormat::RGBA8Unorm };
    Desc.VertexAttributes = {
        { .Location = 0U, .Format = ERenderFormat::RGB32Float },
        { .Location = 1U, .Format = ERenderFormat::RG32Float, .Offset = 12U },
        { .Location = 2U, .Format = ERenderFormat::RGBA32Float, .Offset = 16U, .Rate = ERenderVertexInputRate::Instance },
    };
    Desc.VertexStride   = 20U;
    Desc.InstanceStride = 32U;

    const auto Pipeline = MakeRHIPipelineState( Desc );
    LUMEN_CHECK_HAS_VALUE( Pipeline );
    const RHI::FRHIVertexLayout &Layout = Pipeline->VertexLayout;
    LUMEN_CHECK_EQ( Layout.Buffers.size(), 2ULL );
    LUMEN_CHECK_EQ( Layout.Buffers[0].Slot, *GetVertexBufferSlot( ERenderVertexInputRate::Vertex ) );
    LUMEN_CHECK_EQ( Layout.Buffers[0].Stride, 20U );
    LUMEN_CHECK_TRUE( Layout.Buffers[0].Rate == RHI::ERHIVertexInputRate::Vertex );
    LUMEN_CHECK_EQ( Layout.Buffers[1].Slot, *GetVertexBufferSlot( ERenderVertexInputRate::Instance ) );
    LUMEN_CHECK_EQ( Layout.Buffers[1].Stride, 32U );
    LUMEN_CHECK_TRUE( Layout.Buffers[1].Rate == RHI::ERHIVertexInputRate::Instance );
    LUMEN_CHECK_EQ( Layout.Attributes[1].BufferSlot, Layout.Buffers[0].Slot );
    LUMEN_CHECK_EQ( Layout.Attributes[2].BufferSlot, Layout.Buffers[1].Slot );
    LUMEN_CHECK_EQ( Layout.Attributes[2].Offset, 16U );

    Desc.InstanceStride = 0U;
    LUMEN_CHECK_HAS_ERROR( MakeRHIPipelineState( Desc ) );
}

} // namespace Lumen
