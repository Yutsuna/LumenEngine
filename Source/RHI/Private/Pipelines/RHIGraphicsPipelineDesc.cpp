/**
 * @file RHIGraphicsPipelineDesc.cpp
 * @brief Implements graphics pipeline validation.
 */

#include <RHI/Pipelines/RHIGraphicsPipelineDesc.hpp>
#include <RHI/Types/RHIFormatInfo.hpp>

#include <Algo/Any.hpp>

Lumen::RHI::FRHIExpected Lumen::RHI::FRHIGraphicsPipelineDesc::Validate () const noexcept
{
    if ( not VertexShader or not PixelShader or not Layout or VertexShader->GetDesc().Stage != ERHIShaderStage::Vertex or
         PixelShader->GetDesc().Stage != ERHIShaderStage::Pixel or Topology > ERHIPrimitiveTopology::PatchList or
         ( static_cast<UInt32>( DynamicStates ) & ~0x1FU ) != 0U )
    {
        return MakeUnexpected<FRHIError>( MakeRHIInvalidPipeline( "Invalid graphics pipeline" ) );
    }
    LUMEN_TRY_EXPECT_ERROR( VertexLayout.Validate() );
    LUMEN_TRY_EXPECT_ERROR( Blend.Validate() );
    LUMEN_TRY_EXPECT_ERROR( DepthStencil.Validate() );
    LUMEN_TRY_EXPECT_ERROR( Rasterizer.Validate() );
    LUMEN_TRY_EXPECT_ERROR( Multisample.Validate() );

    if ( Algo::AnyOf( ColorFormats, [] ( const ERHIFormat InFormat ) noexcept -> Bool
    {
        const TOptional<FRHIFormatInfo> Info = TryGetRHIFormatInfo( InFormat );
        return not Info or not Info->HasColor();
    } ) )
    {
        return MakeUnexpected<FRHIError>( MakeRHIInvalidPipeline( "Invalid color attachment format" ) );
    }
    if ( DepthStencilFormat != ERHIFormat::Unknown )
    {
        const TOptional<FRHIFormatInfo> Info = TryGetRHIFormatInfo( DepthStencilFormat );
        if ( not Info or ( not Info->HasDepth() and not Info->HasStencil() ) )
        {
            return MakeUnexpected<FRHIError>( MakeRHIInvalidPipeline( "Invalid depth-stencil attachment format" ) );
        }
    }
    return {};
}
