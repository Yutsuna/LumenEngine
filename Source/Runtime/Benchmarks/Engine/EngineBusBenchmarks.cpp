/**
 * @file EngineBusBenchmarks.cpp
 * @brief Timed evidence for the Runtime service bus hot paths (Publish lookup,
 *        broadcast + subscriber recount, frame-topic dispatch, Request round
 *        trip and the frame limiter wait).
 */

#include <Filesystem/MemoryFileSystem.hpp>

#include <Benchmarks/Benchmark.hpp>
#include <Benchmarks/BenchmarkOptimizer.hpp>

#include <Actor/ActorMessage.hpp>
#include <Actor/ActorTypes.hpp>
#include <Engine/EngineBus.hpp>
#include <Engine/EngineRuntimeLoop.hpp>
#include <Engine/Modules/EngineRendererModule.hpp>
#include <Engine/Modules/EngineShaderModule.hpp>
#include <Engine/Modules/EngineWorldModule.hpp>

#include <HAL/PlatformTime.hpp>
#include <Logging/Logger.hpp>
#include <Services/MulticastDelegate.hpp>
#include <Services/WorldService.hpp>
#include <Services/WorldServiceTestAccess.hpp>
#include <World/SpatialActor.hpp>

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

    /** @brief Relayed event used by the actor-event dispatch benchmarks. */
    struct FBenchChangedEvent final
    {
        LUMEN_ACTOR_EVENT( "Bench.Changed" )

        Lumen::UInt64 Value = 0ULL;
    };

    inline constexpr Lumen::Runtime::TBusEventTopic<FBenchChangedEvent> BenchChangedTopic{
        .Name      = "Bench.Changed",
        .Retention = Lumen::Runtime::EBusTopicRetention::Latest,
    };

    /** @brief Minimal typed actor giving the dispatch benchmarks a real relay target. */
    class FBenchRelayActor final : public Lumen::TSpatialActor<FBenchRelayActor>
    {
    public:

        using Messages = Lumen::TMessageList<>;
        using Events   = Lumen::TEventList<FBenchChangedEvent>;

        using TSpatialActor::TSpatialActor;
    };

    /** @brief Builds one drained-event batch of distinct-slot forged events (bench input). */
    [[nodiscard]] Lumen::TVector<Lumen::FMessage> MakeBenchEvents ( const Lumen::USize InCount ) noexcept
    {
        Lumen::TVector<Lumen::FMessage> Events;
        Events.reserve( InCount );
        for ( Lumen::USize Index = 0ULL; Index < InCount; ++Index )
        {
            const Lumen::UInt32 Slot = static_cast<Lumen::UInt32>( Index + 1ULL );
            Events.push_back( Lumen::FMessage::MakeEvent<FBenchChangedEvent>( Lumen::MakeActorId( Slot, 1U ),
                                                                              FBenchChangedEvent{ .Value = Slot } ) );
        }
        return Events;
    }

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
            Bus.Advertise( Lumen::Runtime::TBusEventTopic<Lumen::Int32>{ .Name = Name }, "Bench" );
        }
        const Lumen::Runtime::TBusEventTopic<Lumen::Int32> TargetTopic{ .Name = Names.front() };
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
            Bus.Advertise( Lumen::Runtime::TBusEventTopic<Lumen::Int32>{ .Name = Name }, "Bench" );
        }
        const Lumen::Runtime::TBusEventTopic<Lumen::Int32> TargetTopic{ .Name = Names.back() };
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
        const Lumen::Runtime::TBusEventTopic<Lumen::Int32> Topic{ .Name = Names.front() };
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
            Bus.Advertise( Lumen::Runtime::TBusEventTopic<Lumen::Int32>{ .Name = Name }, "Bench" );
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
        const Lumen::FSubscription Responder = Bus.Respond(
            Topic, [] ( const Lumen::Runtime::FBusRequestContext &, const Lumen::Int32 &InValue ) noexcept -> Lumen::Int32
        {
            return InValue * 2;
        }, "Bench" );
        const Lumen::Int32 Value = 21;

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
     * Command delivery to one bus subscriber: same broadcast shape as Publish, no retention write.
     */
    LUMEN_BENCHMARK( EngineBusCommand, SendWithSubscriber )
    {
        Lumen::Runtime::FEngineBus Bus;
        const Lumen::Runtime::TBusCommandTopic<Lumen::Int32> Topic{ .Name = "Bench.Command" };
        Bus.Advertise( Topic, "Bench" );

        FIntReceiver Receiver;
        const Lumen::FSubscription Subscription = Bus.Subscribe<&FIntReceiver::Receive>( Topic, &Receiver, "Bench" );
        const Lumen::Int32 Value                = 42;

        State.SetItemsPerIteration( 1ULL );

        for ( auto _ : State )
        {
            Bus.Send( Topic, Value );
        }

        Lumen::Benchmarks::DoNotOptimize( Receiver.Sink );
        static_cast<void>( Subscription );
    }

    /**
     * Actor-event dispatch with a registered but never-activated world cache and no relay:
     * the permanent cost for worlds that are never relayed (early-out path of D4-5').
     */
    LUMEN_BENCHMARK_ARGS( EngineBusDispatch, CacheInactive, 1, 64 )
    {
        const Lumen::USize EventCount = static_cast<Lumen::USize>( State.GetArgument() );
        Lumen::Runtime::FEngineBus Bus;
        Bus.RegisterActorEventCache( 42ULL, 4096ULL );
        const Lumen::TVector<Lumen::FMessage> Events = MakeBenchEvents( EventCount );
        const Lumen::TSpan<const Lumen::FMessage> Span( Events.data(), Events.size() );

        State.SetItemsPerIteration( static_cast<Lumen::UInt64>( EventCount ) );

        for ( auto _ : State )
        {
            Bus.DispatchActorEvents( 42ULL, Span );
        }
    }

    /**
     * Actor-event dispatch with the Latest cache fed (one relay registered, forged senders
     * matching no relay): steady-state per-event cache upsert cost after the first pass
     * filled the cells, i.e. Find + in-place cell update per event.
     */
    LUMEN_BENCHMARK_ARGS( EngineBusDispatch, CacheFed, 1, 64 )
    {
        const Lumen::USize EventCount = static_cast<Lumen::USize>( State.GetArgument() );

        Lumen::Runtime::FEngineBus Bus;
        Lumen::Runtime::FEngineWorldModule WorldModule( Bus );
        if ( not WorldModule.OnStart() )
        {
            State.SetItemsPerIteration( 1ULL );
            for ( auto _ : State )
            {
                Lumen::Benchmarks::DoNotOptimize( EventCount );
            }
            return;
        }
        Bus.Advertise( Lumen::Topics::Frame::Update, "Bench" );

        auto Created = Bus.Request( Lumen::Topics::World::Create, Lumen::FWorldDesc{ .MaxActors = 64ULL } );
        Lumen::FWorldOwner Owner;
        if ( Created )
        {
            Owner = std::move( **Created );
        }
        const auto Spawned = Owner.Spawn<FBenchRelayActor>();
        if ( not Spawned )
        {
            State.SetItemsPerIteration( 1ULL );
            for ( auto _ : State )
            {
                Lumen::Benchmarks::DoNotOptimize( EventCount );
            }
            return;
        }

        Bus.Relay( *Spawned, BenchChangedTopic, "Bench" );

        const Lumen::UInt64 WorldId                  = Owner.GetWorldId();
        const Lumen::TVector<Lumen::FMessage> Events = MakeBenchEvents( EventCount );
        const Lumen::TSpan<const Lumen::FMessage> Span( Events.data(), Events.size() );

        State.SetItemsPerIteration( static_cast<Lumen::UInt64>( EventCount ) );

        for ( auto _ : State )
        {
            Bus.DispatchActorEvents( WorldId, Span );
        }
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

    /**
     * Scoped shader load through the Shader provider after the first compile: caller-scope
     * resolution, manifest lookup and the loader registry hit, with no recompilation.
     */
    LUMEN_BENCHMARK( EngineShaderLoad, CachedScoped )
    {
        Lumen::Runtime::FEngineBus Bus;
        /**
         * INFO: Direct shareable allocation instead of MakeShared here: GCC Release reports
         *       a spurious array-bounds diagnostic when nested MakeShared instantiations
         *       inline into this translation unit (same workaround as in EngineBus caches).
         */

        Lumen::TSharedPtr<Lumen::Filesystem::FMemoryFileSystem> FileSystem{
            Lumen::MakeShareable( new Lumen::Filesystem::FMemoryFileSystem() ) };
        FileSystem->AddFile(
            "Shaders/TriangleGame/Triangle.vert",
            Lumen::FString( "#version 460 core\n"
                            "#include <Lumen/Forward.glsl>\n"
                            "layout( location = LUMEN_ATTRIB_POSITION ) in vec3 InPosition;\n"
                            "layout( location = LUMEN_ATTRIB_COLOR ) in vec3 InColor;\n"
                            "layout( location = 0 ) out vec3 Color;\n"
                            "void main() { gl_Position = Frame.World * vec4( InPosition, 1.0 ); Color = InColor; }\n" ) );
        FileSystem->AddFile( "Shaders/TriangleGame/Triangle.frag",
                             Lumen::FString( "#version 460 core\n"
                                             "layout( location = 0 ) in vec3 Color;\n"
                                             "layout( location = 0 ) out vec4 OutColor;\n"
                                             "void main() { OutColor = vec4( Color, 1.0 ); }\n" ) );

        Lumen::Runtime::FEngineShaderModule::FConfig Config;
        Config.FileSystem        = Lumen::StaticCastSharedPtr<Lumen::Filesystem::IFileSystem>( FileSystem );
        Config.SearchRoots       = { "Shaders" };
        Config.ForwardHeaderText = "#ifndef LUMEN_FORWARD_GLSL\n"
                                   "#define LUMEN_FORWARD_GLSL\n"
                                   "#define LUMEN_ATTRIB_POSITION 0\n"
                                   "#define LUMEN_ATTRIB_COLOR 1\n"
                                   "layout( std140, binding = 0 ) uniform LumenForward\n"
                                   "{\n"
                                   "    mat4 View;\n"
                                   "    mat4 Projection;\n"
                                   "    mat4 World;\n"
                                   "} Frame;\n"
                                   "#endif\n";

        Lumen::Runtime::FEngineShaderModule Provider( Bus, Config );
        Lumen::FShaderManifest Manifest;
        Manifest.OwnerModule = "TriangleGame";
        Manifest.Entries.push_back( Lumen::FShaderManifestEntry{
            .Name = "Triangle", .VertexFile = "TriangleGame/Triangle.vert", .PixelFile = "TriangleGame/Triangle.frag" } );
        Lumen::UInt64 Sink = 0ULL;
        if ( Provider.AddManifest( Manifest ) )
        {
            Sink += 1ULL;
        }
        if ( Provider.OnStart() )
        {
            Sink += 1ULL;
        }

        const Lumen::FString LogicalName = "Triangle";
        const Lumen::Runtime::FBusRequestContext CallerCtx{ .Caller = "TriangleGame" };
        const auto Warm = Bus.Request( Lumen::Topics::Shader::Load, LogicalName, CallerCtx );
        Sink += Warm and *Warm ? 1ULL : 0ULL;

        State.SetItemsPerIteration( 1ULL );

        for ( auto _ : State )
        {
            const auto Result = Bus.Request( Lumen::Topics::Shader::Load, LogicalName, CallerCtx );
            if ( Result and *Result )
            {
                Sink += ( **Result )->InlineConstantBytes;
            }
        }

        Lumen::Benchmarks::DoNotOptimize( Sink );
    }

    /**
     * Geometry creation through the Renderer provider: span validation, CPU copy, monotonic
     * identifier + lease, then retirement and the provider drain on the next PreRender tick.
     * Steady state per iteration (the previous handle drains before the next creation), so
     * registry storage stays bounded across the whole run.
     */
    LUMEN_BENCHMARK( EngineAssetCreate, CreateAndDrain )
    {
        Lumen::Runtime::FEngineBus Bus;
        Lumen::Runtime::FEngineConfig Config;
        Lumen::Runtime::FEngineRendererModule Provider( Bus, Config );
        Lumen::UInt64 Sink = 0ULL;
        if ( Provider.OnStart() )
        {
            Sink += 1ULL;
        }
        Bus.Advertise( Lumen::Topics::Frame::PreRender, "Bench" );

        static constexpr Lumen::Maths::FVec3f Positions[] = {
            Lumen::Maths::FVec3f( 0.0F, 0.62F, 0.0F ),
            Lumen::Maths::FVec3f( -0.62F, -0.45F, 0.0F ),
            Lumen::Maths::FVec3f( 0.62F, -0.45F, 0.0F ),
        };
        static constexpr Lumen::UInt32 Indices[] = { 0U, 1U, 2U };
        const Lumen::FGeometryDesc Desc{ .Positions = { Positions }, .Indices = { Indices } };

        State.SetItemsPerIteration( 1ULL );

        for ( auto _ : State )
        {
            Bus.Publish( Lumen::Topics::Frame::PreRender, Lumen::Runtime::FBusFrameTick{} );
            const auto Created = Bus.Request( Lumen::Topics::Renderer::CreateGeometry, Desc );
            if ( Created and *Created )
            {
                Sink += ( **Created ).GetId().GetValue();
            }
        }

        Lumen::Benchmarks::DoNotOptimize( Sink );
    }

    /**
     * Descriptive spawn cycle: geometry creation, spawn with mesh attachment, actor destruction and
     * the tick-end lease purge, drained by the next PreRender. Steady state per iteration, so actor,
     * mesh and registry storage stay bounded across the whole run.
     */
    LUMEN_BENCHMARK( EngineDescriptiveSpawn, SpawnAttachDestroy )
    {
        Lumen::Runtime::FEngineBus Bus;
        Lumen::Runtime::FEngineConfig Config;
        Lumen::Runtime::FEngineWorldModule WorldModule( Bus );
        Lumen::Runtime::FEngineRendererModule RendererModule( Bus, Config );
        Lumen::UInt64 Sink = 0ULL;
        if ( WorldModule.OnStart() )
        {
            Sink += 1ULL;
        }
        if ( RendererModule.OnStart() )
        {
            Sink += 1ULL;
        }
        Bus.Advertise( Lumen::Topics::Frame::Update, "Bench" );
        Bus.Advertise( Lumen::Topics::Frame::PreRender, "Bench" );

        Lumen::FWorldDesc WorldDesc;
        WorldDesc.MaxActors = 64ULL;
        WorldDesc.Rendering.Emplace( Lumen::FWorldRenderDesc{
            .TransformCapacity = 64ULL, .MeshCapacity = 64ULL, .CameraCapacity = 4ULL, .LightCapacity = 4ULL } );
        auto CreatedWorld = Bus.Request( Lumen::Topics::World::Create, WorldDesc );
        Lumen::FWorldOwner Owner;
        if ( CreatedWorld and *CreatedWorld )
        {
            Owner = std::move( **CreatedWorld );
        }

        static constexpr Lumen::Maths::FVec3f Positions[] = {
            Lumen::Maths::FVec3f( 0.0F, 0.62F, 0.0F ),
            Lumen::Maths::FVec3f( -0.62F, -0.45F, 0.0F ),
            Lumen::Maths::FVec3f( 0.62F, -0.45F, 0.0F ),
        };
        static constexpr Lumen::UInt32 Indices[] = { 0U, 1U, 2U };
        const Lumen::FGeometryDesc GeometryDesc{ .Positions = { Positions }, .Indices = { Indices } };

        State.SetItemsPerIteration( 1ULL );

        for ( auto _ : State )
        {
            Bus.Publish( Lumen::Topics::Frame::PreRender, Lumen::Runtime::FBusFrameTick{} );

            const auto Created = Bus.Request( Lumen::Topics::Renderer::CreateGeometry, GeometryDesc );
            if ( Created and *Created )
            {
                const Lumen::FSpawnDesc SpawnDesc{
                    .Mesh = Lumen::TOptional<Lumen::FMeshAttachment>{ Lumen::FMeshAttachment{ .Geometry = **Created } } };
                const auto Spawned = Owner.Spawn<FBenchRelayActor>( SpawnDesc );
                if ( Spawned )
                {
                    Sink += ( *Spawned ).GetId();
                    static_cast<void>(
                        Runtime::Internal::FWorldServiceTestAccess::GetWorld( Owner )->DestroyActor( ( *Spawned ).GetId() ) );
                }
            }

            /**
             * INFO: The tick-end purge releases the destroyed actor's handles before the next drain.
             */
            Bus.Publish( Lumen::Topics::Frame::Update, Lumen::Runtime::FBusFrameTick{} );
        }

        Lumen::Benchmarks::DoNotOptimize( Sink );
    }

} // namespace

} // namespace Lumen
