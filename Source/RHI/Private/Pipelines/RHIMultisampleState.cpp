/**
 * @file RHIMultisampleState.cpp
 * @brief Implements multisample state validation.
 */

#include <RHI/Pipelines/RHIMultisampleState.hpp>
Lumen::RHI::FRHIExpected Lumen::RHI::FRHIMultisampleState::Validate () const noexcept
{
    if ( ToSampleCount( Count ) == 0U or SampleMask == 0U )
    {
        return MakeUnexpected<FRHIError>( MakeRHIInvalidPipeline( "Invalid multisample state" ) );
    }
    return {};
}
