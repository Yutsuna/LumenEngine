/**
 * @file NullPipelinesTests.cpp
 * @brief Tests immutable Null pipeline objects.
 */

#include <Device/RHIConformanceDeviceFactory.hpp>
#include <Pipelines/NullPipelines.hpp>
#include <Tests/UnitTest.hpp>

#include <RHI/Device/IRHIDevice.hpp>
#include <RHI/Device/RHIBackendCast.hpp>
#include <RHI/Pipelines/RHIGraphicsPipelineDesc.hpp>
#include <RHI/Pipelines/RHIPipelineLayoutDesc.hpp>
#include <RHI/Pipelines/RHIRasterizerState.hpp>
#include <RHI/Shaders/IRHIShader.hpp>

namespace Lumen
{

namespace RHI
{
    namespace
    {

        LUMEN_TEST( NullPipelines, PreserveIdentityTypeAndCompatibility )
        {
            Tests::FNullPipelineLayout Layout( {}, FRHIObjectId{ 1ULL } );
            LUMEN_CHECK_EQ( Layout.GetId().GetValue(), 1ULL );
            LUMEN_CHECK_EQ( Layout.GetHash(), 0ULL );

            FRHIPipelineCompatibility Compatibility;
            Compatibility.LayoutHash       = 9ULL;
            Compatibility.ColorFormats     = { ERHIFormat::RGBA8Unorm };
            Compatibility.VertexLayoutHash = 5ULL;

            Tests::FNullPipeline Pipeline( ERHIPipelineType::Graphics, Compatibility, FRHIRasterizerState{},
                                           FRHIObjectId{ 2ULL } );
            LUMEN_CHECK_EQ( Pipeline.GetId().GetValue(), 2ULL );
            LUMEN_CHECK_EQ( Pipeline.GetType(), ERHIPipelineType::Graphics );
            LUMEN_CHECK_TRUE( Pipeline.GetCompatibility() == Compatibility );
        }

        LUMEN_TEST( NullPipelines, RetainsRasterizerFromDescriptor )
        {
            /**
             * INFO: The Null backend retains the rasterizer state it was created with, so
             *       renderer tests can observe culling decisions made by the forward pass.
             *       Every defined cull mode and the Clockwise front face must round-trip.
             */

            TExpected<TSharedRef<IRHIDevice>, FRHIError> Device = Tests::GetRHIConformanceDeviceFactory().CreateDevice();
            LUMEN_CHECK_TRUE( Device.HasValue() );
            TExpected<TSharedRef<IRHIPipelineLayout>, FRHIError> Layout = ( *Device )->CreatePipelineLayout( {} );
            LUMEN_CHECK_TRUE( Layout.HasValue() );

            const auto MakeShader = [&Device] ( const ERHIShaderStage InStage )
            {
                TExpected<TSharedRef<IRHIShader>, FRHIError> Shader =
                    Tests::GetRHIConformanceDeviceFactory().CreateShader( **Device, InStage );
                LUMEN_CHECK_TRUE( Shader.HasValue() );
                return *Shader;
            };

            const ERHICullMode CullModes[] = { ERHICullMode::None, ERHICullMode::Front, ERHICullMode::Back };
            for ( const ERHICullMode CullMode : CullModes )
            {
                FRHIGraphicsPipelineDesc Desc;
                Desc.VertexShader = MakeShader( ERHIShaderStage::Vertex );
                Desc.PixelShader  = MakeShader( ERHIShaderStage::Pixel );
                Desc.Layout       = *Layout;
                Desc.ColorFormats = { ERHIFormat::RGBA8Unorm };
                Desc.VertexLayout.Buffers.push_back( { .Slot = 0U, .Stride = 12U, .Rate = ERHIVertexInputRate::Vertex } );
                Desc.VertexLayout.Attributes.push_back(
                    { .Location = 0U, .BufferSlot = 0U, .Format = ERHIFormat::RGB32Float, .Offset = 0U } );
                Desc.Rasterizer.Cull      = CullMode;
                Desc.Rasterizer.FrontFace = ERHIFrontFace::Clockwise;

                TExpected<TSharedRef<IRHIPipeline>, FRHIError> Pipeline = ( *Device )->CreateGraphicsPipeline( Desc );
                LUMEN_CHECK_TRUE( Pipeline.HasValue() );
                const TOptional<Tests::FNullPipeline *> Native =
                    TryRHIBackendCast<Tests::FNullPipeline>( static_cast<IRHIObject &>( **Pipeline ) );
                LUMEN_CHECK_TRUE( Native.HasValue() );
                LUMEN_CHECK_EQ( ( *Native )->GetRasterizer().Cull, CullMode );
                LUMEN_CHECK_EQ( ( *Native )->GetRasterizer().FrontFace, ERHIFrontFace::Clockwise );
            }
        }

    } // namespace
} // namespace RHI

} // namespace Lumen
