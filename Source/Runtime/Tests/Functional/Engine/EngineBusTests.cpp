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
    inline constexpr Runtime::TBusTopic<Int32> ValueTopic{ .Name      = "Tests.Value",
                                                           .Retention = Runtime::EBusTopicRetention::Latest };
    inline constexpr Runtime::TBusTopic<Int32> RequiredTopic{ .Name = "Tests.Required" };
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

        [[nodiscard]] Runtime::TRuntimeResult<void> OnStartImpl () noexcept override
        {
            return {};
        }

        Int32 Value = 0;

    private:

        void OnValue ( const Int32 &InValue ) noexcept
        {
            Value = InValue;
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
    Bus.Withdraw( ValueTopic );

    FReceiver LateReceiver;
    FSubscription LateSubscription = Bus.Subscribe<&FReceiver::Receive>( ValueTopic, &LateReceiver, "LateConsumer" );
    LUMEN_CHECK_EQ( LateReceiver.Value, 0 );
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
    FSubscription Responder = Bus.Respond( DoubleRequest, [] ( const Int32 &InValue ) noexcept -> Int32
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
    FSubscription Responder = Bus.Respond( NotifyRequest, [&Receiver] ( const Int32 &InValue ) noexcept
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
    FSubscription First  = Bus.Respond( DoubleRequest, [] ( const Int32 &InValue ) noexcept
    {
        return InValue;
    }, "First" );
    FSubscription Second = Bus.Respond( DoubleRequest, [] ( const Int32 &InValue ) noexcept
    {
        return InValue * 2;
    }, "Second" );

    LUMEN_CHECK_TRUE( First.IsValid() );
    LUMEN_CHECK_FALSE( Second.IsValid() );
    LUMEN_CHECK_HAS_ERROR( Bus.Validate() );
}

} // namespace Lumen
