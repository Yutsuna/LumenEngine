/**
 * @file RHICommandAllocatorBase.cpp
 * @brief Implements tracked command-list recycling.
 */

#include <HAL/LockGuard.hpp>
#include <RHI/Commands/RHICommandAllocatorBase.hpp>

#include <Algo/Any.hpp>
#include <Algo/Find.hpp>

/**
 * Public
 */

Lumen::RHI::FRHICommandAllocatorBase::FRHICommandAllocatorBase ( const ERHIQueueType InQueueType ) noexcept
    : QueueType( InQueueType )
{
    /* */
}

Lumen::RHI::ERHIQueueType Lumen::RHI::FRHICommandAllocatorBase::GetQueueType () const noexcept
{
    return QueueType;
}

Lumen::RHI::FRHIExpected Lumen::RHI::FRHICommandAllocatorBase::Reset ( const FRHITimelineValue InCompleted ) noexcept
{
    const HAL::TLockGuard<HAL::FPlatformRecursiveSharedMutex> Lock( Mutex );
    if ( Algo::AnyOf( Lists, [InCompleted] ( const IRHICommandList *InList ) noexcept -> Bool
    {
        return InList->GetState() == ERHICommandListState::Pending and
               not IsRHICompletionReached( InCompleted, InList->GetCompletion() );
    } ) )
    {
        return MakeUnexpected<FRHIError>(
            MakeRHIInvalidState( ERHIErrorCondition::Command, "Cannot recycle pending command lists" ) );
    }
    for ( IRHICommandList *List : Lists )
    {
        ERHICommandListState State = List->GetState();
        if ( State == ERHICommandListState::Pending )
        {
            LUMEN_TRY_EXPECT_ERROR( List->MarkCompleted( InCompleted ) );
            State = ERHICommandListState::Executable;
        }
        if ( State != ERHICommandListState::Initial )
        {
            LUMEN_TRY_EXPECT_ERROR( List->Reset() );
        }
    }
    return {};
}

void Lumen::RHI::FRHICommandAllocatorBase::RegisterList ( IRHICommandList &InList ) noexcept
{
    const HAL::TLockGuard<HAL::FPlatformRecursiveSharedMutex> Lock( Mutex );
    Lists.push_back( &InList );
}

void Lumen::RHI::FRHICommandAllocatorBase::UnregisterList ( IRHICommandList &InList ) noexcept
{
    const HAL::TLockGuard<HAL::FPlatformRecursiveSharedMutex> Lock( Mutex );
    const auto It = Algo::Find( Lists.begin(), Lists.end(), &InList );
    if ( It != Lists.end() )
    {
        Lists.erase( It );
    }
}
