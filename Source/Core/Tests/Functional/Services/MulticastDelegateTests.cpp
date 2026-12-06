/**
 * @file MulticastDelegateTests.cpp
 * @brief Functional tests for single-thread multicast delegates.
 */

#include <Memory/UniquePtr.hpp>
#include <Services/MulticastDelegate.hpp>
#include <Tests/UnitTest.hpp>

namespace Lumen
{

namespace
{

    struct FCounter
    {
        Int32 Value = 0;

        void AddMember ( const Int32 InAmount ) noexcept
        {
            Value += InAmount;
        }
    };

    void AddValue ( FCounter *const InCounter, const Int32 InAmount ) noexcept
    {
        InCounter->Value += InAmount;
    }

    struct FOrderedReceiver
    {
        TVector<Int32> *Order = nullptr;
        Int32 Id              = 0;
    };

    void RecordOrder ( FOrderedReceiver *const InReceiver, const Int32 ) noexcept
    {
        InReceiver->Order->push_back( InReceiver->Id );
    }

    struct FSelfRemovingReceiver
    {
        FSubscription *Subscription = nullptr;
        Int32 Calls                 = 0;
    };

    void RemoveSelf ( FSelfRemovingReceiver *const InReceiver, const Int32 ) noexcept
    {
        ++InReceiver->Calls;
        InReceiver->Subscription->Reset();
    }

    struct FAddingReceiver
    {
        TMulticastDelegate<Int32> *Delegate = nullptr;
        FCounter *Counter                   = nullptr;
        FSubscription *Added                = nullptr;
        Int32 Calls                         = 0;
    };

    void AddDuringDispatch ( FAddingReceiver *const InReceiver, const Int32 ) noexcept
    {
        ++InReceiver->Calls;
        if ( not InReceiver->Added->IsValid() )
        {
            *InReceiver->Added = InReceiver->Delegate->Subscribe<&AddValue>( InReceiver->Counter );
        }
    }

    /**
     * Public
     */

    LUMEN_TEST( FMulticastDelegate_Broadcast, PreservesSubscriptionOrder )
    {
        TMulticastDelegate<Int32> Delegate( 3ULL );
        TVector<Int32> Order;
        FOrderedReceiver Receivers[] = { { &Order, 1 }, { &Order, 2 }, { &Order, 3 } };
        FSubscription Subscriptions[3];

        for ( USize Index = 0ULL; Index < 3ULL; ++Index )
        {
            Subscriptions[Index] = Delegate.Subscribe<&RecordOrder>( &Receivers[Index] );
        }
        Delegate.Broadcast( 0 );

        LUMEN_CHECK_EQ( Order.size(), 3ULL );
        LUMEN_CHECK_EQ( Order[0], 1 );
        LUMEN_CHECK_EQ( Order[1], 2 );
        LUMEN_CHECK_EQ( Order[2], 3 );
        LUMEN_CHECK_EQ( Delegate.Count(), 3ULL );
    }

    LUMEN_TEST( FMulticastDelegate_Reset, RemovesFirstMiddleAndLast )
    {
        for ( USize RemovedIndex = 0ULL; RemovedIndex < 3ULL; ++RemovedIndex )
        {
            TMulticastDelegate<Int32> Delegate( 3ULL );
            TVector<Int32> Order;
            FOrderedReceiver Receivers[] = { { &Order, 1 }, { &Order, 2 }, { &Order, 3 } };
            FSubscription Subscriptions[3];
            for ( USize Index = 0ULL; Index < 3ULL; ++Index )
            {
                Subscriptions[Index] = Delegate.Subscribe<&RecordOrder>( &Receivers[Index] );
            }

            Subscriptions[RemovedIndex].Reset();
            Subscriptions[RemovedIndex].Reset();
            Delegate.Broadcast( 0 );

            LUMEN_CHECK_EQ( Order.size(), 2ULL );
            LUMEN_CHECK_EQ( Delegate.Count(), 2ULL );
            for ( const Int32 Id : Order )
            {
                LUMEN_CHECK_NOT_EQ( Id, Receivers[RemovedIndex].Id );
            }
        }
    }

    LUMEN_TEST( FMulticastDelegate_Broadcast, SupportsSelfUnsubscribe )
    {
        TMulticastDelegate<Int32> Delegate( 1ULL );
        FSubscription Subscription;
        FSelfRemovingReceiver Receiver{ &Subscription };
        Subscription = Delegate.Subscribe<&RemoveSelf>( &Receiver );

        Delegate.Broadcast( 0 );
        Delegate.Broadcast( 0 );

        LUMEN_CHECK_EQ( Receiver.Calls, 1 );
        LUMEN_CHECK_EQ( Delegate.Count(), 0ULL );
    }

    LUMEN_TEST( FMulticastDelegate_Broadcast, DefersAdditionsUntilNextDispatch )
    {
        TMulticastDelegate<Int32> Delegate( 2ULL );
        FCounter Counter;
        FSubscription Added;
        FAddingReceiver Receiver{ &Delegate, &Counter, &Added };
        FSubscription Initial = Delegate.Subscribe<&AddDuringDispatch>( &Receiver );

        Delegate.Broadcast( 1 );
        LUMEN_CHECK_EQ( Receiver.Calls, 1 );
        LUMEN_CHECK_EQ( Counter.Value, 0 );
        LUMEN_CHECK_EQ( Delegate.Count(), 2ULL );

        Delegate.Broadcast( 2 );
        LUMEN_CHECK_EQ( Receiver.Calls, 2 );
        LUMEN_CHECK_EQ( Counter.Value, 2 );
    }

    LUMEN_TEST( FMulticastDelegate_Broadcast, SkipsCallbackRemovedEarlierInDispatch )
    {
        TMulticastDelegate<Int32> Delegate( 2ULL );
        FSubscription Second;
        FAddingReceiver Receiver{ &Delegate, nullptr, &Second };
        FSubscription First =
            Delegate.Subscribe( TDelegateCallback<Int32>{ &Receiver, [] ( void *const InContext, const Int32 ) noexcept
        {
            static_cast<FAddingReceiver *>( InContext )->Added->Reset();
        } } );
        FCounter Counter;
        Second = Delegate.Subscribe<&AddValue>( &Counter );

        Delegate.Broadcast( 5 );

        LUMEN_CHECK_EQ( Counter.Value, 0 );
        LUMEN_CHECK_EQ( Delegate.Count(), 1ULL );
    }

    LUMEN_TEST( FMulticastDelegate_Subscription, MoveTransfersConnection )
    {
        TMulticastDelegate<Int32> Delegate( 1ULL );
        FCounter Counter;
        FSubscription Source = Delegate.Subscribe<&AddValue>( &Counter );
        FSubscription Destination( std::move( Source ) );

        LUMEN_CHECK_FALSE( Source.IsValid() );
        LUMEN_CHECK_TRUE( Destination.IsValid() );
        Delegate.Broadcast( 4 );

        FSubscription Assigned;
        Assigned = std::move( Destination );
        Assigned.Reset();
        Delegate.Broadcast( 4 );

        LUMEN_CHECK_EQ( Counter.Value, 4 );
        LUMEN_CHECK_EQ( Delegate.Count(), 0ULL );
    }

    LUMEN_TEST( FMulticastDelegate_Subscription, SurvivesEmitterDestruction )
    {
        FSubscription Subscription;
        {
            TMulticastDelegate<Int32> Delegate( 1ULL );
            FCounter Counter;
            Subscription = Delegate.Subscribe<&AddValue>( &Counter );
            LUMEN_CHECK_TRUE( Subscription.IsValid() );
        }

        LUMEN_CHECK_FALSE( Subscription.IsValid() );
        Subscription.Reset();
        LUMEN_CHECK_FALSE( Subscription.IsValid() );
    }

    LUMEN_TEST( FMulticastDelegate_Subscribe, SupportsMemberFunctions )
    {
        TMulticastDelegate<Int32> Delegate( 1ULL );
        FCounter Counter;
        FSubscription Subscription = Delegate.Subscribe<&FCounter::AddMember>( &Counter );

        Delegate.Broadcast( 7 );

        LUMEN_CHECK_EQ( Counter.Value, 7 );
    }

} // namespace

} // namespace Lumen
