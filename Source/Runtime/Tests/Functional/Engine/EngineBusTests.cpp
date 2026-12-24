/**
 * @file EngineBusTests.cpp
 * @brief Functional tests for typed Runtime service topics and requests.
 */

#include <Engine/EngineBus.hpp>
#include <Engine/EngineModule.hpp>
#include <Tests/UnitTest.hpp>

namespace Lumen
{

namespace
{
    inline constexpr Runtime::TBusEventTopic<Int32> ValueTopic{ .Name      = "Tests.Value",
                                                                .Retention = Runtime::EBusTopicRetention::Latest };
    inline constexpr Runtime::TBusEventTopic<Int32> RequiredTopic{ .Name = "Tests.Required" };
    inline constexpr Runtime::TBusCommandTopic<Int32> CommandTopic{ .Name = "Tests.Command" };
    inline constexpr Runtime::TBusCommandTopic<Int32> RequiredCommandTopic{ .Name = "Tests.RequiredCommand" };
    inline constexpr Runtime::TBusCommandTopic<UInt64> ForeignCommandTopic{ .Name = "Tests.Command" };
    inline constexpr Runtime::TBusEventTopic<Int32> CrossKindEventTopic{ .Name = "Tests.CrossKind" };
    inline constexpr Runtime::TBusCommandTopic<Int32> CrossKindCommandTopic{ .Name = "Tests.CrossKind" };
    inline constexpr Runtime::TBusRequestTopic<Int32, Int32> DoubleRequest{ .Name = "Tests.Double" };
    inline constexpr Runtime::TBusRequestTopic<Int32, void> NotifyRequest{ .Name = "Tests.Notify" };

    struct FReceiver
    {
        Int32 Value = 0;

        void Receive ( const Int32 &InValue ) noexcept
        {
            Value = InValue;
        }
    };

    struct FRequestReceiver
    {
        Int32 Calls = 0;
        Int32 Value = 0;

        void Receive ( const Int32 &InValue ) noexcept
        {
            ++Calls;
            Value = InValue;
        }
    };

    /** @brief Module probe exercising the uniform Subscribe(Topic, this, &Method) form. */
    class FSubscribeProbe final : public Runtime::FEngineModule
    {
    public:

        explicit FSubscribeProbe ( Runtime::FEngineBus &InBus ) noexcept : FEngineModule( InBus, "SubscribeProbe" )
        {
            /* */
        }

        void SubscribeToValue () noexcept
        {
            Subscribe( ValueTopic, this, &FSubscribeProbe::OnValue, Runtime::EBusTopicNeed::Optional );
        }

        void SubscribeToCommand () noexcept
        {
            Subscribe( CommandTopic, this, &FSubscribeProbe::OnCommand, Runtime::EBusTopicNeed::Optional );
        }

        void SendCommand ( const Int32 &InValue ) noexcept
        {
            Send( CommandTopic, InValue );
        }

        void PublishValue ( const Int32 &InValue ) noexcept
        {
            Publish( ValueTopic, InValue );
        }

        void AdvertiseInitialValue ( const Int32 &InValue ) noexcept
        {
            Advertise( ValueTopic, InValue );
        }

        [[nodiscard]] Runtime::TRuntimeResult<void> OnStartImpl () noexcept override
        {
            return {};
        }

        Int32 Value        = 0;
        Int32 CommandValue = 0;

    private:

        void OnValue ( const Int32 &InValue ) noexcept
        {
            Value = InValue;
        }

        void OnCommand ( const Int32 &InValue ) noexcept
        {
            CommandValue = InValue;
        }
    };

    /** @brief Probe whose handler stops its own module during the retained-value replay. */
    class FStoppingProbe final : public Runtime::FEngineModule
    {
    public:

        explicit FStoppingProbe ( Runtime::FEngineBus &InBus ) noexcept : FEngineModule( InBus, "StoppingProbe" )
        {
            /* */
        }

        void SubscribeToValue () noexcept
        {
            Subscribe( ValueTopic, this, &FStoppingProbe::OnValue, Runtime::EBusTopicNeed::Optional );
        }

        [[nodiscard]] Runtime::TRuntimeResult<void> OnStartImpl () noexcept override
        {
            return {};
        }

        Int32 Value = 0;

    private:

        void OnValue ( const Int32 &InValue ) noexcept
        {
            Value = InValue;
            OnStop();
        }
    };

    /** @brief Module probe recording request caller identities on both sides of a nested request. */
    class FRequestProbe final : public Runtime::FEngineModule
    {
    public:

        explicit FRequestProbe ( Runtime::FEngineBus &InBus ) noexcept : FEngineModule( InBus, "RequestProbe" )
        {
            /* */
        }

        void RespondToDouble () noexcept
        {
            Respond( DoubleRequest, this, &FRequestProbe::OnDouble );
        }

        [[nodiscard]] TExpected<Int32, Runtime::EBusError> CallDouble ( const Int32 &InValue ) noexcept
        {
            return Request( DoubleRequest, InValue );
        }

        [[nodiscard]] Runtime::TRuntimeResult<void> OnStartImpl () noexcept override
        {
            return {};
        }

        FString OuterCaller;
        FString CallerAfterNested;

    private:

        Int32 OnDouble ( const Runtime::FBusRequestContext &InContext, const Int32 &InValue ) noexcept
        {
            OuterCaller = FString( InContext.Caller );

            /**
             * INFO: The nested request identifies this module as its own caller, independently
             *       of the context this handler was invoked with.
             */

            const auto Nested = Request( NotifyRequest, InValue );
            CallerAfterNested = FString( InContext.Caller );
            return Nested ? InValue * 2 : InValue;
        }
    };

    /** @brief Module probe failing its first start attempt to pin retry semantics. */
    class FFlakyStartProbe final : public Runtime::FEngineModule
    {
    public:

        explicit FFlakyStartProbe ( Runtime::FEngineBus &InBus ) noexcept : FEngineModule( InBus, "FlakyProbe" )
        {
            /* */
        }

        [[nodiscard]] Runtime::TRuntimeResult<void> OnStartImpl () noexcept override
        {
            ++Attempts;
            Subscribe( ValueTopic, this, &FFlakyStartProbe::OnValue, Runtime::EBusTopicNeed::Optional );
            Respond( DoubleRequest, this, &FFlakyStartProbe::OnDouble );
            if ( Attempts == 1 ) [[unlikely]]
            {
                return Runtime::RuntimeFailure( Runtime::ERuntimeStage::Init, Runtime::ERuntimeErrorCode::InvalidState,
                                                "First start attempt fails (test)." );
            }
            return {};
        }

        void PublishValue ( const Int32 &InValue ) noexcept
        {
            Publish( ValueTopic, InValue );
        }

        Int32 Attempts     = 0;
        Int32 Calls        = 0;
        Int32 RespondCalls = 0;

    private:

        void OnValue ( const Int32 & ) noexcept
        {
            ++Calls;
        }

        Int32 OnDouble ( const Runtime::FBusRequestContext &, const Int32 &InValue ) noexcept
        {
            ++RespondCalls;
            return InValue * 2;
        }
    };
} // namespace

LUMEN_TEST( FEngineBus_Latest, ReplaysAndWithdrawsRetainedValue )
{
    Runtime::FEngineBus Bus;
    Bus.Advertise( ValueTopic, "Producer" );
    Bus.Publish( ValueTopic, 42 );

    FReceiver Receiver;
    FSubscription Subscription = Bus.Subscribe<&FReceiver::Receive>( ValueTopic, &Receiver, "Consumer" );
    LUMEN_CHECK_EQ( Receiver.Value, 42 );

    Bus.Publish( ValueTopic, 7 );
    LUMEN_CHECK_EQ( Receiver.Value, 7 );
    Bus.Withdraw( ValueTopic, "Producer" );

    FReceiver LateReceiver;
    FSubscription LateSubscription = Bus.Subscribe<&FReceiver::Receive>( ValueTopic, &LateReceiver, "LateConsumer" );
    LUMEN_CHECK_EQ( LateReceiver.Value, 0 );
}

LUMEN_TEST( FEngineBus_Latest, AWithdrawnTopicIsOfferedToScriptsNoMore )
{
    Runtime::FEngineBus Bus;
    Bus.Advertise( ValueTopic, "Producer" );
    LUMEN_CHECK_TRUE( Bus.FindScriptTopic( ValueTopic.Name ) != nullptr );

    Bus.Withdraw( ValueTopic, "Producer" );
    LUMEN_CHECK_TRUE( Bus.FindScriptTopic( ValueTopic.Name ) == nullptr );
}

LUMEN_TEST( FEngineModule_Subscribe, DeliversLikeBusSubscribe )
{
    Runtime::FEngineBus Bus;
    Bus.Advertise( ValueTopic, "Producer" );

    FSubscribeProbe Probe( Bus );
    Probe.SubscribeToValue();

    FReceiver Receiver;
    FSubscription Subscription = Bus.Subscribe<&FReceiver::Receive>( ValueTopic, &Receiver, "Consumer" );

    Bus.Publish( ValueTopic, 7 );
    LUMEN_CHECK_EQ( Probe.Value, 7 );
    LUMEN_CHECK_EQ( Receiver.Value, 7 );
}

LUMEN_TEST( FEngineModule_Subscribe, ReplaysRetainedValue )
{
    Runtime::FEngineBus Bus;
    Bus.Advertise( ValueTopic, "Producer" );
    Bus.Publish( ValueTopic, 42 );

    FSubscribeProbe Probe( Bus );
    Probe.SubscribeToValue();
    LUMEN_CHECK_EQ( Probe.Value, 42 );
}

LUMEN_TEST( FEngineModule_Subscribe, DiscardsSubscriptionWhenReplayStopsModule )
{
    Runtime::FEngineBus Bus;
    Bus.Advertise( ValueTopic, "Producer" );
    Bus.Publish( ValueTopic, 42 );

    FStoppingProbe Probe( Bus );
    Probe.SubscribeToValue();
    LUMEN_CHECK_EQ( Probe.Value, 42 );

    Bus.Publish( ValueTopic, 9 );
    LUMEN_CHECK_EQ( Probe.Value, 42 );
}

LUMEN_TEST( FEngineModule_Subscribe, StopsAfterModuleStop )
{
    Runtime::FEngineBus Bus;
    Bus.Advertise( ValueTopic, "Producer" );

    FSubscribeProbe Probe( Bus );
    Probe.SubscribeToValue();

    Bus.Publish( ValueTopic, 7 );
    LUMEN_CHECK_EQ( Probe.Value, 7 );

    Probe.OnStop();
    Bus.Publish( ValueTopic, 9 );
    LUMEN_CHECK_EQ( Probe.Value, 7 );
}

LUMEN_TEST( FEngineBus_Validate, RejectsRequiredSubscriptionWithoutPublisher )
{
    Runtime::FEngineBus Bus;
    FReceiver Receiver;
    FSubscription Subscription = Bus.Subscribe<&FReceiver::Receive>( RequiredTopic, &Receiver, "Consumer" );

    const auto Validated = Bus.Validate();
    LUMEN_CHECK_HAS_ERROR( Validated );
    LUMEN_CHECK_FALSE( Validated.Error().Message.empty() );
}

LUMEN_TEST( FEngineBus_Request, ReturnsValueAndStopsAfterUnsubscribe )
{
    Runtime::FEngineBus Bus;
    FSubscription Responder =
        Bus.Respond( DoubleRequest, [] ( const Runtime::FBusRequestContext &, const Int32 &InValue ) noexcept -> Int32
    {
        return InValue * 2;
    }, "Doubler" );

    auto Result = Bus.Request( DoubleRequest, 21 );
    LUMEN_CHECK_HAS_VALUE( Result );
    LUMEN_CHECK_EQ( *Result, 42 );

    Responder.Reset();
    Result = Bus.Request( DoubleRequest, 1 );
    LUMEN_CHECK_HAS_ERROR( Result );
    LUMEN_CHECK_EQ( Result.Error(), Runtime::EBusError::NoResponder );
}

LUMEN_TEST( FEngineBus_Request, SupportsVoidAndOwnerDetach )
{
    Runtime::FEngineBus Bus;
    FRequestReceiver Receiver;
    FSubscription Responder =
        Bus.Respond( NotifyRequest, [&Receiver] ( const Runtime::FBusRequestContext &, const Int32 &InValue ) noexcept
    {
        Receiver.Receive( InValue );
    }, "Receiver" );

    auto Result = Bus.Request( NotifyRequest, 9 );
    LUMEN_CHECK_HAS_VALUE( Result );
    LUMEN_CHECK_EQ( Receiver.Calls, 1 );
    LUMEN_CHECK_EQ( Receiver.Value, 9 );

    Bus.Detach( "Receiver" );
    Result = Bus.Request( NotifyRequest, 10 );
    LUMEN_CHECK_HAS_ERROR( Result );
    LUMEN_CHECK_EQ( Receiver.Calls, 1 );
}

LUMEN_TEST( FEngineBus_Validate, RejectsDuplicateResponder )
{
    Runtime::FEngineBus Bus;
    FSubscription First  = Bus.Respond( DoubleRequest, [] ( const Runtime::FBusRequestContext &, const Int32 &InValue ) noexcept
    {
        return InValue;
    }, "First" );
    FSubscription Second = Bus.Respond( DoubleRequest, [] ( const Runtime::FBusRequestContext &, const Int32 &InValue ) noexcept
    {
        return InValue * 2;
    }, "Second" );

    LUMEN_CHECK_TRUE( First.IsValid() );
    LUMEN_CHECK_FALSE( Second.IsValid() );
    LUMEN_CHECK_HAS_ERROR( Bus.Validate() );
}

LUMEN_TEST( FEngineModule_Request, InjectsModuleNameAsCaller )
{
    Runtime::FEngineBus Bus;
    FString RecordedCaller;
    FSubscription Responder = Bus.Respond(
        DoubleRequest, [&RecordedCaller] ( const Runtime::FBusRequestContext &InContext, const Int32 &InValue ) noexcept -> Int32
    {
        RecordedCaller = FString( InContext.Caller );
        return InValue * 2;
    }, "Doubler" );

    FRequestProbe Probe( Bus );
    const auto Result = Probe.CallDouble( 21 );
    LUMEN_CHECK_HAS_VALUE( Result );
    LUMEN_CHECK_EQ( *Result, 42 );
    LUMEN_CHECK( RecordedCaller == "RequestProbe" );

    const auto CallerLess = Bus.Request( DoubleRequest, 1 );
    LUMEN_CHECK_HAS_VALUE( CallerLess );
    LUMEN_CHECK( RecordedCaller.empty() );
}

LUMEN_TEST( FEngineModule_Request, NestedRequestKeepsCallerIdentities )
{
    Runtime::FEngineBus Bus;
    FRequestProbe Probe( Bus );
    Probe.RespondToDouble();

    FString NotifyCaller;
    FSubscription NotifyResponder =
        Bus.Respond( NotifyRequest, [&NotifyCaller] ( const Runtime::FBusRequestContext &InContext, const Int32 & ) noexcept
    {
        NotifyCaller = FString( InContext.Caller );
    }, "Notifier" );

    const auto Result = Bus.Request( DoubleRequest, 5, Runtime::FBusRequestContext{ .Caller = "ExternalGame" } );
    LUMEN_CHECK_HAS_VALUE( Result );
    LUMEN_CHECK_EQ( *Result, 10 );
    LUMEN_CHECK( Probe.OuterCaller == "ExternalGame" );
    LUMEN_CHECK( NotifyCaller == "RequestProbe" );
    LUMEN_CHECK( Probe.CallerAfterNested == "ExternalGame" );
}

LUMEN_TEST( FEngineBus_Request, ReentrantDetachAndReRespondInsideHandlerDoesNotErase )
{
    Runtime::FEngineBus Bus;
    Int32 FirstCalls   = 0;
    Int32 SecondCalls  = 0;
    Bool bDetachedOnce = false;
    FSubscription Replacement;
    FSubscription First = Bus.Respond( DoubleRequest,
                                       [&Bus, &FirstCalls, &SecondCalls, &bDetachedOnce, &Replacement] (
                                           const Runtime::FBusRequestContext &, const Int32 &InValue ) noexcept -> Int32
    {
        ++FirstCalls;
        if ( not bDetachedOnce )
        {
            bDetachedOnce = true;
            Bus.Detach( "FirstOwner" );
            Replacement =
                Bus.Respond( DoubleRequest,
                             [&SecondCalls] ( const Runtime::FBusRequestContext &, const Int32 &InSecondValue ) noexcept -> Int32
            {
                ++SecondCalls;
                return InSecondValue * 100;
            }, "FirstOwner" );
        }
        return InValue * 2;
    },
                                       "FirstOwner" );

    /**
     * INFO: The mid-dispatch Detach+re-Respond must not erase the entry being broadcast:
     *       the first request still completes through the original handler, and the
     *       replacement registration is refused while dispatch is in flight.
     */

    const auto FirstResult = Bus.Request( DoubleRequest, 21 );
    LUMEN_CHECK_HAS_VALUE( FirstResult );
    LUMEN_CHECK_EQ( *FirstResult, 42 );
    LUMEN_CHECK_EQ( FirstCalls, 1 );
    LUMEN_CHECK_EQ( SecondCalls, 0 );

    const auto DetachedResult = Bus.Request( DoubleRequest, 1 );
    LUMEN_CHECK_HAS_ERROR( DetachedResult );

    /**
     * INFO: Once dispatch has finished, the same-owner resurrection path applies again.
     */

    FSubscription Third =
        Bus.Respond( DoubleRequest, [&SecondCalls] ( const Runtime::FBusRequestContext &, const Int32 &InValue ) noexcept -> Int32
    {
        ++SecondCalls;
        return InValue * 100;
    }, "FirstOwner" );
    const auto ResurrectedResult = Bus.Request( DoubleRequest, 2 );
    LUMEN_CHECK_HAS_VALUE( ResurrectedResult );
    LUMEN_CHECK_EQ( *ResurrectedResult, 200 );
    LUMEN_CHECK_EQ( SecondCalls, 1 );
}

LUMEN_TEST( FEngineModule_Start, FailedStartStaysRetryable )
{
    Runtime::FEngineBus Bus;
    FFlakyStartProbe Probe( Bus );

    /**
     * INFO: The first OnStart fails inside OnStartImpl; the latch must not stick, or the
     *       retry would report success for a module that never started.
     */

    LUMEN_CHECK_HAS_ERROR( Probe.OnStart() );
    LUMEN_CHECK_EQ( Probe.Attempts, 1 );
    LUMEN_CHECK_HAS_VALUE( Probe.OnStart() );
    LUMEN_CHECK_EQ( Probe.Attempts, 2 );
    LUMEN_CHECK_HAS_VALUE( Probe.OnStart() );
    LUMEN_CHECK_EQ( Probe.Attempts, 2 );

    /**
     * INFO: The failed first attempt subscribed before failing; rollback must have
     *       disconnected it so the retried subscription is the only handler left.
     */

    Probe.PublishValue( 7 );
    LUMEN_CHECK_EQ( Probe.Calls, 1 );

    /**
     * INFO: The responder registered by the failed attempt was detached by the rollback;
     *       the retry's same-owner Respond must resurrect it exactly once.
     */

    const auto Doubled = Bus.Request( DoubleRequest, 21 );
    LUMEN_CHECK_HAS_VALUE( Doubled );
    LUMEN_CHECK_EQ( *Doubled, 42 );
    LUMEN_CHECK_EQ( Probe.RespondCalls, 1 );
    const auto DoubledAgain = Bus.Request( DoubleRequest, 10 );
    LUMEN_CHECK_HAS_VALUE( DoubledAgain );
    LUMEN_CHECK_EQ( *DoubledAgain, 20 );
    LUMEN_CHECK_EQ( Probe.RespondCalls, 2 );
}

LUMEN_TEST( FEngineBus_Command, DeliversToSubscriber )
{
    Runtime::FEngineBus Bus;
    Bus.Advertise( CommandTopic, "Producer" );

    FReceiver Receiver;
    FSubscription Subscription = Bus.Subscribe<&FReceiver::Receive>( CommandTopic, &Receiver, "Consumer" );

    Bus.Send( CommandTopic, 7 );

    LUMEN_CHECK_EQ( Receiver.Value, 7 );
    LUMEN_CHECK_EQ( Bus.GetDroppedCommandCount( CommandTopic.Name ), 0ULL );
}

LUMEN_TEST( FEngineBus_Command, SendWithoutSubscriberDropsAndCounts )
{
    Runtime::FEngineBus Bus;

    Bus.Send( CommandTopic, 1 );
    Bus.Send( CommandTopic, 2 );

    LUMEN_CHECK_EQ( Bus.GetDroppedCommandCount( CommandTopic.Name ), 2ULL );

    FReceiver Receiver;
    FSubscription Subscription = Bus.Subscribe<&FReceiver::Receive>( CommandTopic, &Receiver, "Consumer" );
    Bus.Send( CommandTopic, 9 );

    LUMEN_CHECK_EQ( Receiver.Value, 9 );
    LUMEN_CHECK_EQ( Bus.GetDroppedCommandCount( CommandTopic.Name ), 2ULL );

    Subscription.Reset();
    Bus.Send( CommandTopic, 3 );

    LUMEN_CHECK_EQ( Receiver.Value, 9 );
    LUMEN_CHECK_EQ( Bus.GetDroppedCommandCount( CommandTopic.Name ), 3ULL );
    LUMEN_CHECK_EQ( Bus.GetDroppedCommandCount( "Tests.Unknown" ), 0ULL );
}

LUMEN_TEST( FEngineBus_Statistics, CountsLiveTopicsTheirServicesAndEveryDrop )
{
    static constexpr Runtime::TBusEventTopic<Int32> OtherService{ .Name = "Other.Event" };
    static constexpr Runtime::TBusRequestTopic<Int32, Int32> OtherRequest{ .Name = "Other.Request" };

    Runtime::FEngineBus Bus;
    LUMEN_CHECK_EQ( Bus.GetStatistics().TopicCount, 0ULL );
    LUMEN_CHECK_EQ( Bus.GetStatistics().ServiceCount, 0ULL );

    Bus.Advertise( CommandTopic, "Producer" );
    Bus.Advertise( OtherService, "Other" );
    FSubscription Responder = Bus.Respond( OtherRequest, [] ( const Runtime::FBusRequestContext &, const Int32 &InValue ) noexcept
    {
        return InValue;
    }, "Other" );
    Bus.Send( CommandTopic, 1 );
    Bus.Send( CommandTopic, 2 );

    const Runtime::FBusStatistics Wired = Bus.GetStatistics();
    LUMEN_CHECK_EQ( Wired.TopicCount, 3ULL );
    LUMEN_CHECK_EQ( Wired.ServiceCount, 2ULL );
    LUMEN_CHECK_EQ( Wired.DroppedCommandCount, 2ULL );

    /** NOTE: A module that leaves takes its topics with it; what was lost stays counted. */
    Bus.Detach( "Other" );
    Bus.Detach( "Producer" );
    const Runtime::FBusStatistics Emptied = Bus.GetStatistics();
    LUMEN_CHECK_EQ( Emptied.TopicCount, 0ULL );
    LUMEN_CHECK_EQ( Emptied.ServiceCount, 0ULL );
    LUMEN_CHECK_EQ( Emptied.DroppedCommandCount, 2ULL );
}

LUMEN_TEST( FEngineBus_Validate, RejectsRequiredCommandSubscriptionWithoutPublisher )
{
    Runtime::FEngineBus Bus;

    FReceiver Receiver;
    FSubscription Subscription = Bus.Subscribe<&FReceiver::Receive>( RequiredCommandTopic, &Receiver, "Consumer" );

    const auto Rejected = Bus.Validate();
    LUMEN_CHECK_HAS_ERROR( Rejected );
    LUMEN_CHECK_FALSE( Rejected.Error().Message.empty() );

    Bus.Advertise( RequiredCommandTopic, "Producer" );

    LUMEN_CHECK_HAS_VALUE( Bus.Validate() );
}

LUMEN_TEST( FEngineBus_Validate, DetachRemovesCommandRequiredOwner )
{
    Runtime::FEngineBus Bus;

    FReceiver Receiver;
    FSubscription Subscription = Bus.Subscribe<&FReceiver::Receive>( RequiredCommandTopic, &Receiver, "Consumer" );

    Bus.Detach( "Consumer" );

    LUMEN_CHECK_HAS_VALUE( Bus.Validate() );
}

LUMEN_TEST( FEngineBus_Validate, RejectsCommandPayloadMismatch )
{
    Runtime::FEngineBus Bus;

    FReceiver Receiver;
    FSubscription Subscription = Bus.Subscribe<&FReceiver::Receive>( CommandTopic, &Receiver, "Consumer" );

    /**
     * INFO: Sending under a foreign payload type flags the mismatch on the existing command
     *       state; Validate then reports it instead of silently splitting the channel.
     */
    Bus.Send( ForeignCommandTopic, 7ULL );

    const auto Validated = Bus.Validate();
    LUMEN_CHECK_HAS_ERROR( Validated );
    LUMEN_CHECK_FALSE( Validated.Error().Message.empty() );
}

LUMEN_TEST( FEngineBus_Validate, RejectsCrossKindNameCollision )
{
    Runtime::FEngineBus Bus;
    Bus.Advertise( CrossKindEventTopic, "Producer" );

    FReceiver Receiver;
    FSubscription Subscription =
        Bus.Subscribe<&FReceiver::Receive>( CrossKindCommandTopic, &Receiver, "Consumer", Runtime::EBusTopicNeed::Optional );

    /**
     * INFO: One name identifies exactly one channel: an event topic and a command topic
     *       sharing a name is a wiring error even when each side is internally consistent.
     */
    const auto Validated = Bus.Validate();
    LUMEN_CHECK_HAS_ERROR( Validated );
    LUMEN_CHECK_FALSE( Validated.Error().Message.empty() );
}

LUMEN_TEST( FEngineModule_Command, SendDeliversToBusSubscriber )
{
    Runtime::FEngineBus Bus;

    FReceiver Receiver;
    FSubscription Subscription =
        Bus.Subscribe<&FReceiver::Receive>( CommandTopic, &Receiver, "Consumer", Runtime::EBusTopicNeed::Optional );

    FSubscribeProbe Probe( Bus );
    Probe.SendCommand( 11 );

    LUMEN_CHECK_EQ( Receiver.Value, 11 );
}

LUMEN_TEST( FEngineModule_Command, SubscribeReceivesBusSend )
{
    Runtime::FEngineBus Bus;
    Bus.Advertise( CommandTopic, "Producer" );

    FSubscribeProbe Probe( Bus );
    Probe.SubscribeToCommand();

    Bus.Send( CommandTopic, 13 );

    LUMEN_CHECK_EQ( Probe.CommandValue, 13 );
}

LUMEN_TEST( FEngineModule_Command, StopsAfterModuleStop )
{
    Runtime::FEngineBus Bus;

    FSubscribeProbe Probe( Bus );
    Probe.SubscribeToCommand();

    Bus.Send( CommandTopic, 7 );
    LUMEN_CHECK_EQ( Probe.CommandValue, 7 );

    Probe.OnStop();
    Bus.Send( CommandTopic, 9 );

    LUMEN_CHECK_EQ( Probe.CommandValue, 7 );
    LUMEN_CHECK_EQ( Bus.GetDroppedCommandCount( CommandTopic.Name ), 1ULL );
}

LUMEN_TEST( FEngineModule_Publish, ImpliesAdvertiseForRequiredSubscriber )
{
    Runtime::FEngineBus Bus;

    FReceiver Receiver;
    FSubscription Subscription = Bus.Subscribe<&FReceiver::Receive>( ValueTopic, &Receiver, "Consumer" );

    LUMEN_CHECK_HAS_ERROR( Bus.Validate() );

    FSubscribeProbe Probe( Bus );
    Probe.PublishValue( 42 );

    LUMEN_CHECK_EQ( Receiver.Value, 42 );
    LUMEN_CHECK_HAS_VALUE( Bus.Validate() );

    /**
     * INFO: Repeated publishes by the same owner advertise idempotently; Validate stays green.
     */
    Probe.PublishValue( 43 );

    LUMEN_CHECK_EQ( Receiver.Value, 43 );
    LUMEN_CHECK_HAS_VALUE( Bus.Validate() );
}

LUMEN_TEST( FEngineModule_Advertise, InitialValueReplaysToLateSubscriber )
{
    Runtime::FEngineBus Bus;

    FSubscribeProbe Probe( Bus );
    Probe.AdvertiseInitialValue( 42 );

    FReceiver Receiver;
    FSubscription Subscription = Bus.Subscribe<&FReceiver::Receive>( ValueTopic, &Receiver, "Consumer" );

    LUMEN_CHECK_EQ( Receiver.Value, 42 );
}

} // namespace Lumen
