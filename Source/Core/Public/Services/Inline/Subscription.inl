/**
 * @file Subscription.inl
 * @brief Inline implementation of FSubscription.
 */

#pragma once

#include <Services/Subscription.hpp>

/**
 * Public
 */

namespace Lumen
{

/**
 * Subscription
 */

/* */

inline FSubscription::FSubscription ( FSubscription &&InOther ) noexcept
    : Control( std::move( InOther.Control ) ), Id( InOther.Id )
{
    InOther.Id = 0ULL;
}

/* */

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

/* */

inline FSubscription::~FSubscription () noexcept
{
    Reset();
}

/* */

inline void FSubscription::Reset () noexcept
{
    if ( Control.IsValid() and Control->Owner != nullptr )
    {
        Control->Disconnect( Control->Owner, Id );
    }
    Control.Reset();
    Id = 0ULL;
}

/* */

inline Bool FSubscription::IsValid () const noexcept
{
    return Control.IsValid() and Control->Owner != nullptr;
}

/* */

inline FSubscription::FSubscription ( TSharedPtr<Internal::FDelegateControl> InControl, const UInt64 InId ) noexcept
    : Control( std::move( InControl ) ), Id( InId )
{
    /* */
}

} // namespace Lumen
