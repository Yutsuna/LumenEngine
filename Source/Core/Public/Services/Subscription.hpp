/**
 * @file Subscription.hpp
 * @brief Move-only connection to one multicast delegate callback.
 */

#pragma once

#include <CoreExport.hpp>
#include <Services/MulticastDelegate.hpp>

namespace Lumen
{

class CORE_EXPORT FSubscription final : public FNonCopyable
{
public:

    FSubscription () noexcept = default;
    FSubscription ( FSubscription &&InOther ) noexcept;
    FSubscription &operator=( FSubscription &&InOther ) noexcept;
    ~FSubscription () noexcept;

public:

    /** @brief Disconnects the callback; safe after the emitting delegate has died. */
    void Reset () noexcept;
    [[nodiscard]] Bool IsValid () const noexcept;

private:

    FSubscription ( TSharedPtr<Internal::FDelegateControl> InControl, UInt64 InId ) noexcept;

private:

    TSharedPtr<Internal::FDelegateControl> Control;
    UInt64 Id = 0ULL;

    template <typename... TArgs> friend class TMulticastDelegate;
};

} // namespace Lumen

#include "Inline/Subscription.inl"
