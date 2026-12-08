/**
 * @file RHIBlendState.cpp
 * @brief Implements blend state validation.
 */

#include <RHI/Pipelines/RHIBlendState.hpp>

#include <Algo/Any.hpp>

Lumen::RHI::FRHIExpected Lumen::RHI::FRHIBlendState::Validate () const noexcept
{
    if ( Algo::AnyOf( Attachments, [] ( const auto &InAttachment ) noexcept -> Bool
    {
        return InAttachment.WriteMask > 0xFU or InAttachment.ColorOp > ERHIBlendOp::Max or
               InAttachment.AlphaOp > ERHIBlendOp::Max or InAttachment.SourceColor > ERHIBlendFactor::InverseDestinationColor or
               InAttachment.DestinationColor > ERHIBlendFactor::InverseDestinationColor or
               InAttachment.SourceAlpha > ERHIBlendFactor::InverseDestinationColor or
               InAttachment.DestinationAlpha > ERHIBlendFactor::InverseDestinationColor;
    } ) )
    {
        return MakeUnexpected<FRHIError>( MakeRHIInvalidPipeline( "Invalid blend attachment" ) );
    }
    return {};
}
