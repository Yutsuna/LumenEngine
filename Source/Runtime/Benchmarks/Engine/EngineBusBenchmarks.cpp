/**
 * @file EngineBusBenchmarks.cpp
 * @brief Timed evidence for the Runtime service bus hot paths (Publish lookup,
 *        broadcast + subscriber recount, frame-topic dispatch, Request round
 *        trip and the frame limiter wait).
 */

#include <Benchmarks/Benchmark.hpp>
#include <Benchmarks/BenchmarkOptimizer.hpp>

#include <Engine/EngineBus.hpp>
#include <Engine/EngineRuntimeLoop.hpp>

#include <HAL/PlatformTime.hpp>
#include <Logging/Logger.hpp>
#include <Services/MulticastDelegate.hpp>

#include <String/String.hpp>
#include <Templates/Vector.hpp>

namespace Lumen
{

namespace
{

    LUMEN_LOG_DEFINE_CATEGORY( LogRuntimeBenchmark, "RuntimeBenchmark" );

    struct FIntReceiver
    {
        Lumen::Int64 Sink = 0;

        void Receive ( const Lumen::Int32 &InValue ) noexcept
        {
            Sink += InValue;
        }
    };

    struct FTickReceiver
    {
        Lumen::Float64 Sink = 0.0;

        void OnTick ( const Lumen::Runtime::FBusFrameTick &InTick ) noexcept
        {
            Sink += InTick.DeltaSeconds + InTick.Alpha;
        }
    };

    /**
     * @brief Builds a topic name whose least significant digits come first, so two
     *        distinct generated names diverge within the first characters — like
     *        the real service topics ("Frame.Input", "Input.KeyDown", ...), whose
     *        prefixes differ early.
     */
    [[nodiscard]] Lumen::FString MakeTopicName ( const Lumen::USize InIndex ) noexcept
    {
        Lumen::FString Name  = "Bench.";
        Lumen::USize Divisor = 1ULL;
        for ( Lumen::UInt32 DigitPosition = 0U; DigitPosition < 5U; ++DigitPosition )
        {
            const Lumen::USize Digit = ( InIndex / Divisor ) % 10ULL;
            Name += static_cast<Lumen::AnsiChar>( '0' + static_cast<Lumen::Int32>( Digit ) );
            Divisor *= 10ULL;
        }
        Name += ".Topic";
        return Name;
    }

    [[nodiscard]] Lumen::TVector<Lumen::FString> MakeTopicNames ( const Lumen::USize InCount ) noexcept
    {
        Lumen::TVector<Lumen::FString> Names;
        Names.reserve( InCount );
        for ( Lumen::USize NameIndex = 0ULL; NameIndex < InCount; ++NameIndex )
        {
            Names.emplace_back( MakeTopicName( NameIndex ) );
        }
        return Names;
    }

    [[nodiscard]] Lumen::Int64 SumReceiverSinks ( const Lumen::TVector<FIntReceiver> &InReceivers ) noexcept
    {
        Lumen::Int64 Sum = 0;
        for ( const FIntReceiver &Receiver : InReceivers )
        {
            Sum += Receiver.Sink;
        }
        return Sum;
    }

    /**
     * Micro
     */

    /**
     * Publish on the first registered topic: best-case position for the linear
     * topic lookup, zero subscribers (isolates lookup + empty broadcast).
     */
    LUMEN_BENCHMARK_ARGS( EngineBusPublish, LookupFirstTopic, 15, 64, 256, 1024 )
    {
        const Lumen::USize TopicCount = static_cast<Lumen::USize>( State.GetArgument() );
        Lumen::Runtime::FEngineBus Bus;
        const Lumen::TVector<Lumen::FString> Names = MakeTopicNames( TopicCount );
        for ( const Lumen::FString &Name : Names )
        {
            Bus.Advertise( Lumen::Runtime::TBusTopic<Lumen::Int32>{ .Name = Name }, "Bench" );
        }
        const Lumen::Runtime::TBusTopic<Lumen::Int32> TargetTopic{ .Name = Names.front() };
        const Lumen::Int32 Value = 42;

        State.SetItemsPerIteration( 1ULL );

        for ( auto _ : State )
        {
            Bus.Publish( TargetTopic, Value );
        }
    }

    /**
     * Publish on the last registered topic: worst-case position for the linear
     * topic lookup, zero subscribers. The delta against LookupFirstTopic is the
     * cost of scanning every preceding topic name.
     */
    LUMEN_BENCHMARK_ARGS( EngineBusPublish, LookupLastTopic, 15, 64, 256, 1024 )
    {
        const Lumen::USize TopicCount = static_cast<Lumen::USize>( State.GetArgument() );
        Lumen::Runtime::FEngineBus Bus;
        const Lumen::TVector<Lumen::FString> Names = MakeTopicNames( TopicCount );
        for ( const Lumen::FString &Name : Names )
        {
            Bus.Advertise( Lumen::Runtime::TBusTopic<Lumen::Int32>{ .Name = Name }, "Bench" );
        }
        const Lumen::Runtime::TBusTopic<Lumen::Int32> TargetTopic{ .Name = Names.back() };
        const Lumen::Int32 Value = 42;

        State.SetItemsPerIteration( 1ULL );

        for ( auto _ : State )
        {
            Bus.Publish( TargetTopic, Value );
        }
    }

    /**
     * Publish through the bus with 1, 4 or 8 subscribers: topic lookup +
     * broadcast + the post-broadcast subscriber recount (Publish returns Count()).
     */
    LUMEN_BENCHMARK_ARGS( EngineBusPublish, WithSubscribers, 1, 4, 8 )
    {
        const Lumen::USize SubscriberCount = static_cast<Lumen::USize>( State.GetArgument() );

        Lumen::Runtime::FEngineBus Bus;
        const Lumen::TVector<Lumen::FString> Names = MakeTopicNames( 1ULL );
        const Lumen::Runtime::TBusTopic<Lumen::Int32> Topic{ .Name = Names.front() };
        Bus.Advertise( Topic, "Bench" );

        Lumen::TVector<FIntReceiver> Receivers;
        Receivers.reserve( SubscriberCount );
        for ( Lumen::USize ReceiverIndex = 0ULL; ReceiverIndex < SubscriberCount; ++ReceiverIndex )
        {
            Receivers.emplace_back();
        }

        Lumen::TVector<Lumen::FSubscription> Subscriptions;
        Subscriptions.reserve( SubscriberCount );
        for ( FIntReceiver &Receiver : Receivers )
        {
            Subscriptions.emplace_back( Bus.Subscribe<&FIntReceiver::Receive>( Topic, &Receiver, "Bench" ) );
        }

        const Lumen::Int32 Value = 42;
        State.SetItemsPerIteration( static_cast<Lumen::UInt64>( SubscriberCount ) );

        for ( auto _ : State )
        {
            Bus.Publish( Topic, Value );
        }

        Lumen::Benchmarks::DoNotOptimize( SumReceiverSinks( Receivers ) );
    }

    /**
     * The same broadcast straight on the underlying Core delegate, without the
     * bus: no topic lookup, no subscriber recount. The delta against
     * WithSubscribers is the bus overhead per publish.
     */
    LUMEN_BENCHMARK_ARGS( EngineBusPublish, DelegateDirect, 1, 4, 8 )
    {
        const Lumen::USize SubscriberCount = static_cast<Lumen::USize>( State.GetArgument() );

        Lumen::TMulticastDelegate<const Lumen::Int32 &> Delegate{ 8ULL };

        Lumen::TVector<FIntReceiver> Receivers;
        Receivers.reserve( SubscriberCount );
        for ( Lumen::USize ReceiverIndex = 0ULL; ReceiverIndex < SubscriberCount; ++ReceiverIndex )
        {
            Receivers.emplace_back();
        }

        Lumen::TVector<Lumen::FSubscription> Subscriptions;
        Subscriptions.reserve( SubscriberCount );
        for ( FIntReceiver &Receiver : Receivers )
        {
            Subscriptions.emplace_back( Delegate.Subscribe<&FIntReceiver::Receive>( &Receiver ) );
        }

        const Lumen::Int32 Value = 42;
        State.SetItemsPerIteration( static_cast<Lumen::UInt64>( SubscriberCount ) );

        for ( auto _ : State )
        {
            Delegate.Broadcast( Value );
        }

        Lumen::Benchmarks::DoNotOptimize( SumReceiverSinks( Receivers ) );
    }

    /**
     * One frame of bus dispatch as published by the runtime loop: the three
     * Frame topics, behind twelve unrelated topics, one subscriber each.
     */
    LUMEN_BENCHMARK( EngineBusPublish, FrameTopicsPerFrame )
    {
        Lumen::Runtime::FEngineBus Bus;
        const Lumen::TVector<Lumen::FString> Names = MakeTopicNames( 12ULL );
        for ( const Lumen::FString &Name : Names )
        {
            Bus.Advertise( Lumen::Runtime::TBusTopic<Lumen::Int32>{ .Name = Name }, "Bench" );
        }
        Bus.Advertise( Lumen::Topics::Frame::Input, "Bench" );
        Bus.Advertise( Lumen::Topics::Frame::Update, "Bench" );
        Bus.Advertise( Lumen::Topics::Frame::PreRender, "Bench" );

        FTickReceiver InputReceiver;
        FTickReceiver UpdateReceiver;
        FTickReceiver PreRenderReceiver;
        const Lumen::FSubscription InputSubscription =
            Bus.Subscribe<&FTickReceiver::OnTick>( Lumen::Topics::Frame::Input, &InputReceiver, "Bench" );
        const Lumen::FSubscription UpdateSubscription =
            Bus.Subscribe<&FTickReceiver::OnTick>( Lumen::Topics::Frame::Update, &UpdateReceiver, "Bench" );
        const Lumen::FSubscription PreRenderSubscription =
            Bus.Subscribe<&FTickReceiver::OnTick>( Lumen::Topics::Frame::PreRender, &PreRenderReceiver, "Bench" );

        const Lumen::Runtime::FBusFrameTick Tick{ .DeltaSeconds = 1.0 / 60.0, .Alpha = 0.5 };
        State.SetItemsPerIteration( 3ULL );

        for ( auto _ : State )
        {
            Bus.Publish( Lumen::Topics::Frame::Input, Tick );
            Bus.Publish( Lumen::Topics::Frame::Update, Tick );
            Bus.Publish( Lumen::Topics::Frame::PreRender, Tick );
        }

        Lumen::Benchmarks::DoNotOptimize( InputReceiver.Sink + UpdateReceiver.Sink + PreRenderReceiver.Sink );
        static_cast<void>( InputSubscription );
        static_cast<void>( UpdateSubscription );
        static_cast<void>( PreRenderSubscription );
    }

    /**
     * Synchronous request/response round trip through the type-erased bus entry.
     */
    LUMEN_BENCHMARK( EngineBusPublish, RequestRoundTrip )
    {
        Lumen::Runtime::FEngineBus Bus;
        const Lumen::Runtime::TBusRequestTopic<Lumen::Int32, Lumen::Int32> Topic{ .Name = "Bench.Double" };
        const Lumen::FSubscription Responder = Bus.Respond( Topic, [] ( const Lumen::Int32 &InValue ) noexcept -> Lumen::Int32
        {
            return InValue * 2;
        }, "Bench" );
        const Lumen::Int32 Value             = 21;

        State.SetItemsPerIteration( 1ULL );

        for ( auto _ : State )
        {
            const auto Result = Bus.Request( Topic, Value );
            if ( Result )
            {
                Lumen::Benchmarks::DoNotOptimize( *Result );
            }
        }

        static_cast<void>( Responder );
    }

    /**
     * Macro
     */

    /**
     * Sixty capped waits at 60 FPS (one nominal second). This measures wall time
     * per Wait() only, through the framework and the HAL wall delta logged per
     * sample. The CPU cost of the yield-spin tail of WaitUntil() is deliberately
     * NOT probed here: Core's HAL exposes no process-CPU-time primitive
     * (FPlatformTime is wall Seconds()/Sleep()), and the std clock used by an
     * earlier version of this probe was measured to track wall time under
     * MSYS2/MinGW (a pure 200 ms waitable-timer sleep reported a full 200 ms
     * delta), so it would have reported a false CPU figure.
     */
    LUMEN_MACRO_BENCHMARK( EngineFrameLimiter, Wait60Fps )
    {
        Lumen::Runtime::Internal::FFrameLimiter Limiter{ 60U };
        State.SetItemsPerIteration( 60ULL );

        /**
         * Control (untimed, before the measured loop): HAL wall delta over a pure
         * 200 ms HAL sleep (waitable timer on Windows). Sanity-checks the wall
         * clock used below; it says nothing about CPU consumption.
         */
        const Lumen::Float64 ControlStartSeconds = Lumen::HAL::FPlatformTime::Seconds();
        Lumen::HAL::FPlatformTime::Sleep( 0.2 );
        const Lumen::Float64 ControlSeconds = Lumen::HAL::FPlatformTime::Seconds() - ControlStartSeconds;
        Lumen::Benchmarks::DoNotOptimize( ControlSeconds );
        LUMEN_LOG_INFO( LogRuntimeBenchmark, "FrameLimiterWait60 control: HAL sleep 0.2 s measured {:.3f} s wall.",
                        ControlSeconds );

        for ( auto _ : State )
        {
            const Lumen::Float64 WaitsStartSeconds = Lumen::HAL::FPlatformTime::Seconds();
            for ( Lumen::UInt32 WaitIndex = 0U; WaitIndex < 60U; ++WaitIndex )
            {
                Limiter.Wait();
            }
            const Lumen::Float64 WaitsSeconds = Lumen::HAL::FPlatformTime::Seconds() - WaitsStartSeconds;
            Lumen::Benchmarks::DoNotOptimize( WaitsSeconds );
            LUMEN_LOG_INFO( LogRuntimeBenchmark, "FrameLimiterWait60: 60 waits measured {:.3f} s wall.", WaitsSeconds );
        }
    }

} // namespace

} // namespace Lumen
