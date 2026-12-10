/**
 * @file RHISubmitDesc.cpp
 * @brief Implements submission descriptor validation.
 */

#include <RHI/Queue/RHISubmitDesc.hpp>

#include <Algo/Any.hpp>
Lumen::RHI::FRHIExpected Lumen::RHI::FRHISubmitDesc::Validate () const noexcept
{
    if ( not Completion.IsValid() or ( CommandLists.empty() and Signals.empty() ) )
    {
        return MakeUnexpected<FRHIError>( MakeRHIInvalidQueue( "Submission has no work or completion value" ) );
    }
    if ( Algo::AnyOf( CommandLists, [] ( const auto &InList ) noexcept -> Bool
    {
        return InList->GetState() != ERHICommandListState::Executable;
    } ) )
    {
        return MakeUnexpected<FRHIError>(
            MakeRHIInvalidState( ERHIErrorCondition::Queue, "Only executable command lists can be submitted" ) );
    }
    for ( USize First = 0U; First < Signals.size(); ++First )
    {
        const auto &Signal = Signals[First];
        if ( not Signal.Semaphore or Signal.Value == 0ULL )
        {
            return MakeUnexpected<FRHIError>( MakeRHIInvalidQueue( "Invalid semaphore signal" ) );
        }
        const ERHISemaphoreType Type = Signal.Semaphore->GetDesc().Type;
        if ( ( Type == ERHISemaphoreType::Binary and Signal.Value != 1ULL ) or
             ( Type == ERHISemaphoreType::Timeline and Signal.Value <= Signal.Semaphore->GetValue() ) )
        {
            return MakeUnexpected<FRHIError>( MakeRHIInvalidQueue( "Invalid semaphore signal" ) );
        }
        for ( USize Second = First + 1U; Second < Signals.size(); ++Second )
        {
            if ( Signals[Second].Semaphore.Get() == Signal.Semaphore.Get() )
            {
                return MakeUnexpected<FRHIError>( MakeRHIInvalidQueue( "Duplicate semaphore signal" ) );
            }
        }
    }
    if ( Algo::AnyOf( Waits, [] ( const auto &InWait ) noexcept -> Bool
    {
        return not InWait.Semaphore or ( InWait.Semaphore->GetDesc().Type == ERHISemaphoreType::Binary and InWait.Value != 1ULL );
    } ) )
    {
        return MakeUnexpected<FRHIError>( MakeRHIInvalidQueue( "Invalid semaphore wait" ) );
    }
    return {};
}
