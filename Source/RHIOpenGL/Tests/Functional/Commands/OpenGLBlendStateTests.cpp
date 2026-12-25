/**
 * @file OpenGLBlendStateTests.cpp
 * @brief The blending and write mask authored in a pipeline, read back from a real GL device.
 */

#include "OpenGLRenderFixture.hpp"

#include <RHI/Commands/RHIDrawArguments.hpp>
#include <RHI/Pipelines/IRHIPipeline.hpp>
#include <RHI/Pipelines/RHIGraphicsPipelineDesc.hpp>
#include <RHI/Pipelines/RHIPipelineLayoutDesc.hpp>

#include <Tests/UnitTest.hpp>

#include <format>

namespace Lumen
{

namespace
{

    using namespace RHI;
    using namespace RHIOpenGL::Tests;

    constexpr UInt32 TargetCount  = 2U;
    constexpr UInt32 TargetSize   = 4U;
    constexpr UInt32 ChannelCount = 4U;

    /** @brief What every case is drawn over; no channel of it equals the source's, so each state leaves its own mark. */
    constexpr FRHIColorClearValue ClearColor{ .Color = { 1.0F, 0.0F, 0.5F, 1.0F } };

    /** @brief A full-screen triangle writing half-covered premultiplied green to both targets. */
    constexpr FStringView VertexSource = R"(#version 460 core
void main ()
{
    gl_Position = vec4( vec2( gl_VertexID & 1, gl_VertexID >> 1 ) * 4.0 - 1.0, 0.0, 1.0 );
}
)";
    constexpr FStringView PixelSource  = R"(#version 460 core
layout( location = 0 ) out vec4 First;
layout( location = 1 ) out vec4 Second;
void main ()
{
    First  = vec4( 0.0, 0.5, 0.0, 0.5 );
    Second = First;
}
)";

    constexpr FRHIBlendAttachmentState Opaque{};
    constexpr FRHIBlendAttachmentState Premultiplied{ .bEnabled         = true,
                                                      .DestinationColor = ERHIBlendFactor::InverseSourceAlpha,
                                                      .DestinationAlpha = ERHIBlendFactor::InverseSourceAlpha };
    constexpr FRHIBlendAttachmentState Additive{
        .bEnabled = true, .DestinationColor = ERHIBlendFactor::One, .DestinationAlpha = ERHIBlendFactor::One };
    constexpr FRHIBlendAttachmentState Subtractive{ .bEnabled         = true,
                                                    .DestinationColor = ERHIBlendFactor::One,
                                                    .ColorOp          = ERHIBlendOp::ReverseSubtract,
                                                    .DestinationAlpha = ERHIBlendFactor::One,
                                                    .AlphaOp          = ERHIBlendOp::ReverseSubtract };
    constexpr FRHIBlendAttachmentState Darkest{ .bEnabled = true, .ColorOp = ERHIBlendOp::Min, .AlphaOp = ERHIBlendOp::Min };
    constexpr FRHIBlendAttachmentState RedAndBlueOnly{ .WriteMask = 0b0101U };

    /** @brief The states of the two targets and the color each must end with. */
    struct FBlendCase final
    {
        FStringView Name;
        FRHIBlendAttachmentState Blends[TargetCount];
        Int32 Expected[TargetCount][ChannelCount];
    };

    /** @brief The targets and shaders shared by every case. */
    class FBlendFixture final
    {
    public:

        FBlendFixture ()
            : VertexShader( Fixture.MakeShader( ERHIShaderStage::Vertex, VertexSource ) ),
              PixelShader( Fixture.MakeShader( ERHIShaderStage::Pixel, PixelSource ) ),
              Layout( Require( Fixture.GetDevice().CreatePipelineLayout( {} ) ) )
        {
            for ( UInt32 Target = 0U; Target < TargetCount; ++Target )
            {
                Targets.push_back( Fixture.MakeTarget( ERHIFormat::RGBA8Unorm ) );
            }
        }

        /** @brief Clears both targets, draws over them with InBlends and checks the first pixel of each. */
        void Check ( const FBlendCase &InCase, const Bool bInPipelineFirst )
        {
            FRHIGraphicsPipelineDesc Desc;
            Desc.VertexShader = VertexShader;
            Desc.PixelShader  = PixelShader;
            Desc.Layout       = Layout;
            Desc.ColorFormats.assign( TargetCount, ERHIFormat::RGBA8Unorm );
            Desc.Blend.Attachments.assign( InCase.Blends, InCase.Blends + TargetCount );
            const TSharedRef<IRHIPipeline> Pipeline = Require( Fixture.GetDevice().CreateGraphicsPipeline( Desc ) );

            Fixture.Submit( [&] ( IRHICommandList &InList )
            {
                if ( bInPipelineFirst )
                {
                    LUMEN_CHECK_HAS_VALUE( InList.SetPipeline( Pipeline ) );
                }
                LUMEN_CHECK_HAS_VALUE( InList.BeginRendering( Fixture.MakeRendering( Targets, &ClearColor ) ) );
                if ( not bInPipelineFirst )
                {
                    LUMEN_CHECK_HAS_VALUE( InList.SetPipeline( Pipeline ) );
                }
                LUMEN_CHECK_HAS_VALUE( InList.Draw( { .VertexCount = 3U } ) );
                LUMEN_CHECK_HAS_VALUE( InList.EndRendering() );
            } );

            for ( UInt32 Target = 0U; Target < TargetCount; ++Target )
            {
                const TVector<Byte> Texels = Fixture.Read( Targets[Target] );
                for ( UInt32 Channel = 0U; Channel < ChannelCount; ++Channel )
                {
                    const Int32 Actual   = static_cast<Int32>( Texels[Channel] );
                    const Int32 Expected = InCase.Expected[Target][Channel];
                    LUMEN_CHECK_MSG(
                        Actual >= Expected - 1 and Actual <= Expected + 1,
                        std::format( "{}: target {}, channel {} is {}, not {}.", InCase.Name, Target, Channel, Actual, Expected )
                            .c_str() );
                }
            }
        }

    private:

        FOpenGLRenderFixture Fixture{ TargetSize };
        TSharedRef<IRHIShader> VertexShader;
        TSharedRef<IRHIShader> PixelShader;
        TSharedRef<IRHIPipelineLayout> Layout;
        TVector<FRenderTarget> Targets;
    };

    LUMEN_TEST( OpenGLBlendState, EveryAttachmentBlendsAndMasksAsAuthored )
    {
        /**
         * INFO: The cases share one device on purpose: each must undo what the previous left in GL, and the load clear
         *       that follows the masked ones must fill the channels they masked.
         */
        const FBlendCase Cases[] = {
            { "Opaque then premultiplied", { Opaque, Premultiplied }, { { 0, 128, 0, 128 }, { 128, 128, 64, 255 } } },
            { "Additive then subtractive", { Additive, Subtractive }, { { 255, 128, 128, 255 }, { 255, 0, 128, 128 } } },
            { "Masked then darkest", { RedAndBlueOnly, Darkest }, { { 0, 0, 0, 255 }, { 0, 0, 0, 128 } } },
            { "Premultiplied then masked", { Premultiplied, RedAndBlueOnly }, { { 128, 128, 64, 255 }, { 0, 0, 0, 255 } } },
            { "Opaque twice", { Opaque, Opaque }, { { 0, 128, 0, 128 }, { 0, 128, 0, 128 } } },
        };

        FBlendFixture Fixture;
        for ( const Bool bPipelineFirst : { false, true } )
        {
            for ( const FBlendCase &Case : Cases )
            {
                Fixture.Check( Case, bPipelineFirst );
            }
        }
    }

} // namespace

} // namespace Lumen
