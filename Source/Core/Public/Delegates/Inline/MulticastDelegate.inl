/**
 * @file MulticastDelegate.inl
 * @brief Template implementation of TMulticastDelegate.
 */

#pragma once

#include "Algo/ForEach.hpp"
#include <Delegates/MulticastDelegate.hpp>

#include <Core/CoreDefinitions.hpp>
#include <Templates/Invoke.hpp>

#include <type_traits>
#include <utility>

namespace Lumen
{

/**
 * Subscription
 */

inline FSubscription::FSubscription ( FSubscription &&InOther ) noexcept
    : Control( std::move( InOther.Control ) ), Id( InOther.Id )
{
    InOther.Id = 0ULL;
}

inline FSubscription &FSubscription::operator=( FSubscription &&InOther ) noexcept
{
    if ( this != &InOther )
    {
        Reset();
        Control    = std::move( InOther.Control );
        Id         = InOther.Id;
        InOther.Id = 0ULL;
    }
    return *this;
}

inline FSubscription::~FSubscription () noexcept
{
    Reset();
}

inline void FSubscription::Reset () noexcept
{
    if ( Control.IsValid() and Control->Owner != nullptr )
    {
        Control->Disconnect( Control->Owner, Id );
    }
    Control.Reset();
    Id = 0ULL;
}

inline Bool FSubscription::IsValid () const noexcept
{
    return Control.IsValid() and Control->Owner != nullptr;
}

inline FSubscription::FSubscription ( TSharedPtr<Internal::FDelegateControl> InControl, const UInt64 InId ) noexcept
    : Control( std::move( InControl ) ), Id( InId )
{
    /* */
}

/**
 * Multicast Control
 */

template <typename... TArgs>
TMulticastDelegate<TArgs...>::TMulticastDelegate () noexcept
    : Control( MakeShared<Internal::FDelegateControl>() ), OwnerThread( FThread::GetCurrentId() ), Capacity( 0ULL )
{
    Control->Owner      = this;
    Control->Disconnect = &TMulticastDelegate::Disconnect;
}

template <typename... TArgs>
TMulticastDelegate<TArgs...>::TMulticastDelegate ( const USize InCapacity ) noexcept : TMulticastDelegate()
{
    Reserve( InCapacity );
}

template <typename... TArgs> TMulticastDelegate<TArgs...>::~TMulticastDelegate () noexcept
{
    AssertThread();
    LUMEN_ASSERT( DispatchDepth == 0ULL );
    Control->Owner      = nullptr;
    Control->Disconnect = nullptr;
}

template <typename... TArgs> void TMulticastDelegate<TArgs...>::Reserve ( const USize InCapacity ) noexcept
{
    AssertThread();
    LUMEN_ASSERT( Entries.empty() );
    Entries.reserve( InCapacity );
    Capacity = InCapacity;
}

template <typename... TArgs>
FSubscription TMulticastDelegate<TArgs...>::Subscribe ( const TDelegateCallback<TArgs...> &InCallback ) noexcept
{
    AssertThread();
    if ( InCallback.Function == nullptr or Entries.size() >= Capacity or NextId == 0ULL )
    {
        LUMEN_ASSERT( false );
        return {};
    }
    Entries.push_back( FEntry{ .Callback = InCallback, .Id = NextId++ } );
    return FSubscription( Control, Entries.back().Id );
}

template <typename... TArgs>
template <auto InFunction, typename TContext>
FSubscription TMulticastDelegate<TArgs...>::Subscribe ( TContext *const InContext ) noexcept
{
    LUMEN_ASSERT( InContext != nullptr );
    return Subscribe( TDelegateCallback<TArgs...>{
        .Context = InContext,
        .Function =
            [] ( void *const InErasedContext, TArgs... InCallbackArgs ) noexcept( noexcept(
                Invoke( InFunction, static_cast<TContext *>( InErasedContext ), std::forward<TArgs>( InCallbackArgs )... ) ) )
    {
        Invoke( InFunction, static_cast<TContext *>( InErasedContext ), std::forward<TArgs>( InCallbackArgs )... );
    },
    } );
}

template <typename... TArgs>
void TMulticastDelegate<TArgs...>::Broadcast ( TArgs... InArgs ) noexcept(
    ( std::is_nothrow_invocable_v<void ( * )( void *, TArgs... ), void *, TArgs...> ))
{
    AssertThread();
    const USize DispatchCount = Entries.size();
    ++DispatchDepth;

    for ( USize Index = 0ULL; Index < DispatchCount; ++Index )
    {
        const FEntry Entry = Entries[Index];
        if ( Entry.Id != 0ULL )
        {
            Entry.Callback.Function( Entry.Callback.Context, InArgs... );
        }
    }

    --DispatchDepth;
    if ( DispatchDepth == 0ULL )
    {
        Compact();
    }
}

template <typename... TArgs> USize TMulticastDelegate<TArgs...>::Num () const noexcept
{
    AssertThread();
    USize Count = 0ULL;

    Algo::ForEach( Entries, [&Count] ( const FEntry &Entry )
    {
        Count += Entry.Id != 0ULL ? 1ULL : 0ULL;
    } );
    return Count;
}

template <typename... TArgs> void TMulticastDelegate<TArgs...>::AssertThread () const noexcept
{
    LUMEN_ASSERT( OwnerThread == FThread::GetCurrentId() );
}

template <typename... TArgs> void TMulticastDelegate<TArgs...>::Disconnect ( const UInt64 InId ) noexcept
{
    AssertThread();
    for ( FEntry &Entry : Entries )
    {
        if ( Entry.Id == InId )
        {
            Entry.Id = 0ULL;
            break;
        }
    }
    if ( DispatchDepth == 0ULL )
    {
        Compact();
    }
}

template <typename... TArgs> void TMulticastDelegate<TArgs...>::Disconnect ( void *const InOwner, const UInt64 InId ) noexcept
{
    static_cast<TMulticastDelegate *>( InOwner )->Disconnect( InId );
}

template <typename... TArgs> void TMulticastDelegate<TArgs...>::Compact () noexcept
{
    USize WriteIndex = 0ULL;
    for ( USize ReadIndex = 0ULL; ReadIndex < Entries.size(); ++ReadIndex )
    {
        if ( Entries[ReadIndex].Id != 0ULL )
        {
            if ( WriteIndex != ReadIndex )
            {
                Entries[WriteIndex] = Entries[ReadIndex];
            }
            ++WriteIndex;
        }
    }
    Entries.resize( WriteIndex );
}

} // namespace Lumen
