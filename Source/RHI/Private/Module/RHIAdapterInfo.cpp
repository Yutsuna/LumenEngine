/**
 * @file RHIAdapterInfo.cpp
 * @brief Implements adapter information validation.
 */
#include <RHI/Module/RHIAdapterInfo.hpp>

#include <Algo/Any.hpp>

Lumen::RHI::FRHIExpected Lumen::RHI::FRHIAdapterInfo::Validate () const noexcept
{
    if ( AdapterId == 0ULL or Name.empty() or BackendName.empty() or QueueFamilies.empty() )
    {
        return MakeUnexpected<FRHIError>( MakeRHIInvalidDevice( "Adapter requires identity and at least one queue family" ) );
    }

    LUMEN_EXPECT( ValidateCapabilities, Capabilities.Validate() );
    LUMEN_EXPECT( ValidateLimits, Limits.Validate() );

    if ( Algo::AnyOf( QueueFamilies, [] ( const FRHIQueueFamilyInfo &InFamily ) noexcept -> Bool
    {
        return InFamily.Count == 0U or InFamily.Type >= ERHIQueueType::Count;
    } ) )
    {
        return MakeUnexpected<FRHIError>( MakeRHIInvalidQueue( "Invalid adapter queue family" ) );
    }
    return {};
}
