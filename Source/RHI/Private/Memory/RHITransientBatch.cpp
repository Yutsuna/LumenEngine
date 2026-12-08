/**
 * @file RHITransientBatch.cpp
 * @brief Implements transient batch validation.
 */

#include <RHI/Memory/RHITransientBatch.hpp>

#include <Algo/Any.hpp>

/**
 * Public
 */

Lumen::Bool Lumen::RHI::FRHITransientDesc::Validate () const noexcept
{
    return Lifetime.IsValid() and Requirements.ToAllocationDesc().HasValue();
}

/* */

Lumen::RHI::FRHIExpected Lumen::RHI::FRHITransientBatch::Validate () const noexcept
{
    if ( Algo::AnyOf( Requests, [] ( const FRHITransientDesc &InRequest ) noexcept -> Bool
    {
        return not InRequest.Validate();
    } ) )
    {
        return MakeUnexpected<FRHIError>( MakeRHIInvalidMemory( "Invalid transient request" ) );
    }
    return {};
}
