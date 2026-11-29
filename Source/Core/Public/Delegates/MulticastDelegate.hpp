/**
 * @file MulticastDelegate.hpp
 * @brief Single-thread multicast delegate with stable, move-only subscriptions.
 */

#pragma once

#include <Core/CoreTypes.hpp>
#include <Core/NonCopyable.hpp>

#include <Memory/SharedPtr.hpp>
#include <Templates/Vector.hpp>
#include <Thread/Thread.hpp>

namespace Lumen
{

namespace Internal
{

    /**
     * @struct FDelegateControl
     * @brief Shared connection endpoint; it never owns the emitting delegate.
     */
    struct FDelegateControl
    {
        void *Owner                                     = nullptr;
        void ( *Disconnect )( void *, UInt64 ) noexcept = nullptr;
    };

} // namespace Internal

/**
 * @class FSubscription
 * @brief Move-only connection to one multicast delegate callback.
 */
class FSubscription final : public FNonCopyable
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

/**
 * @struct TDelegateCallback
 * @brief Allocation-free erased callback pair.
 */
template <typename... TArgs> struct TDelegateCallback
{
    void *Context                          = nullptr;
    void ( *Function )( void *, TArgs... ) = nullptr;
};

/**
 * @class TMulticastDelegate
 * @brief Ordered callback list for a single game thread.
 * @details Removing a callback during a broadcast leaves a tombstone. Additions
 *          wait until the next broadcast; dispatch itself performs no allocation.
 */
template <typename... TArgs> class TMulticastDelegate final : public FNonCopyable
{
public:

    TMulticastDelegate () noexcept;
    explicit TMulticastDelegate ( USize InCapacity ) noexcept;
    ~TMulticastDelegate () noexcept;

public:

    /** @brief Reserves callback storage. Must be called before subscribing. */
    void Reserve ( USize InCapacity ) noexcept;
    [[nodiscard]] FSubscription Subscribe ( const TDelegateCallback<TArgs...> &InCallback ) noexcept;

    /** @brief Binds a free function or non-static member function without a callable allocation. */
    template <auto InFunction, typename TContext> [[nodiscard]] FSubscription Subscribe ( TContext *InContext ) noexcept;

    void
    Broadcast ( TArgs... InArgs ) noexcept( ( std::is_nothrow_invocable_v<void ( * )( void *, TArgs... ), void *, TArgs...> ));
    [[nodiscard]] USize Num () const noexcept;

private:

    struct FEntry
    {
        TDelegateCallback<TArgs...> Callback;
        UInt64 Id = 0ULL;
    };

    void AssertThread () const noexcept;
    void Disconnect ( UInt64 InId ) noexcept;
    static void Disconnect ( void *InOwner, UInt64 InId ) noexcept;
    void Compact () noexcept;

private:

    TSharedRef<Internal::FDelegateControl> Control;
    TVector<FEntry> Entries;
    FThread::FId OwnerThread;
    USize Capacity;
    UInt64 NextId       = 1ULL;
    USize DispatchDepth = 0ULL;
};

} // namespace Lumen

#include "Inline/MulticastDelegate.inl"
