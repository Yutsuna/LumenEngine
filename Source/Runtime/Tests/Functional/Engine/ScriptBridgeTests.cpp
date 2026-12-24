/**
 * @file ScriptBridgeTests.cpp
 * @brief The engine driven by name only: bus topics, script objects and actor types.
 */

#include <Tests/UnitTest.hpp>

#include <Filesystem/MemoryFileSystem.hpp>

#include <Actors/ActorTypeRegistrar.hpp>
#include <Engine/Modules/EngineApplicationModule.hpp>
#include <Engine/Modules/EngineEnvironmentModule.hpp>
#include <Engine/Modules/EngineInputModule.hpp>
#include <Engine/Modules/EngineOrbitModule.hpp>
#include <Engine/Modules/EngineRendererModule.hpp>
#include <Engine/Modules/EngineShaderModule.hpp>
#include <Engine/Modules/EngineWorldModule.hpp>
#include <Services/WorldServiceTestAccess.hpp>

#include <Algo/Any.hpp>

#include <World/SpatialActor.hpp>

#include <utility>

namespace Lumen
{

namespace
{

    struct FProbePing
    {
        LUMEN_ACTOR_MESSAGE( "Probe.Ping", 1 )

        Float32 Strength = 1.0F;
    };

    /* */

    Float32 LastPingStrength = 0.0F;

    class AProbeActor final : public TSpatialActor<AProbeActor>
    {
    public:

        using Messages = TMessageList<FProbePing>;

        using TSpatialActor::TSpatialActor;

        void Handle ( const FProbePing &InPing ) noexcept
        {
            LastPingStrength = InPing.Strength;
        }
    };

    /* */

    class FProbeModule final : public Runtime::FEngineModule
    {
    public:

        explicit FProbeModule ( Runtime::FEngineBus &InBus ) noexcept : FEngineModule( InBus, "Probe" )
        {
        }

        ~FProbeModule () noexcept override
        {
            OnStop();
        }

    protected:

        [[nodiscard]] Runtime::TRuntimeResult<void> OnStartImpl () noexcept override
        {
            return Runtime::FActorTypeRegistrar{ GetProviderScope() }.Register<AProbeActor>( "Probe" );
        }
    };

    /* */

    class FRecordingCallable final : public Script::ICallable
    {
    public:

        [[nodiscard]] Script::TScriptResult<Script::FValue> Call ( TSpan<const Script::FValue> InArguments ) noexcept override
        {
            ++Calls;
            if ( not InArguments.empty() )
            {
                Last = InArguments[0];
            }
            if ( DropOnCall != nullptr )
            {
                *DropOnCall = {};
            }
            return Script::FValue::MakeNull();
        }

        UInt32 Calls = 0U;
        Script::FValue Last;
        Runtime::FScriptSubscription *DropOnCall = nullptr;
    };

    /* */

    /**
     * @struct FBridgeFixture
     * @brief The headless providers, driven the way a console would.
     */
    struct FBridgeFixture
    {
        FBridgeFixture ()
        {
            FileSystem->AddFile( "Shaders/TriangleGame/Triangle.vert",
                                 "#version 460 core\n"
                                 "layout( std140, binding = 0 ) uniform LumenForward { mat4 View; mat4 Projection; mat4 World; } "
                                 "Frame;\n"
                                 "layout( location = 0 ) in vec3 InPosition;\n"
                                 "layout( location = 1 ) in vec3 InColor;\n"
                                 "layout( location = 0 ) out vec3 Color;\n"
                                 "void main() { gl_Position = Frame.Projection * Frame.View * Frame.World * vec4( InPosition, "
                                 "1.0 ); Color = InColor; }\n" );
            FileSystem->AddFile( "Shaders/TriangleGame/Triangle.frag", "#version 460 core\n"
                                                                       "layout( location = 0 ) in vec3 Color;\n"
                                                                       "layout( location = 0 ) out vec4 OutColor;\n"
                                                                       "void main() { OutColor = vec4( Color, 1.0 ); }\n" );
            FShaderManifest Manifest;
            Manifest.OwnerModule = "TriangleGame";
            Manifest.Entries.push_back( FShaderManifestEntry{
                .Name = "Triangle", .VertexFile = "TriangleGame/Triangle.vert", .PixelFile = "TriangleGame/Triangle.frag" } );
            LUMEN_CHECK_HAS_VALUE( Shader.AddManifest( std::move( Manifest ) ) );

            LUMEN_CHECK_HAS_VALUE( Shader.OnStart() );
            LUMEN_CHECK_HAS_VALUE( Renderer.OnStart() );
            LUMEN_CHECK_HAS_VALUE( Application.OnStart() );
            LUMEN_CHECK_HAS_VALUE( World.OnStart() );
            LUMEN_CHECK_HAS_VALUE( Input.OnStart() );
            LUMEN_CHECK_HAS_VALUE( Orbit.OnStart() );
            LUMEN_CHECK_HAS_VALUE( Environment.OnStart() );
            Bus.Advertise( Topics::Frame::Input, "Test" );
            Bus.Advertise( Topics::Frame::Update, "Test" );
            Bus.Advertise( Topics::Frame::PreRender, "Test" );
        }

        [[nodiscard]] static Runtime::FEngineShaderModule::FConfig
        MakeShaderConfig ( const TSharedPtr<Filesystem::FMemoryFileSystem> &InFileSystem ) noexcept
        {
            Runtime::FEngineShaderModule::FConfig ShaderConfig;
            ShaderConfig.FileSystem  = StaticCastSharedPtr<Filesystem::IFileSystem>( InFileSystem );
            ShaderConfig.SearchRoots = { "Shaders" };
            return ShaderConfig;
        }

        [[nodiscard]] Script::TScriptResult<Script::FValue> Request ( const FStringView InTopic, const Script::FValue &InPayload )
        {
            const Runtime::FBusScriptCodec *const Codec = Bus.FindScriptTopic( InTopic );
            LUMEN_CHECK_MSG( Codec != nullptr and Codec->Request != nullptr, "not a scriptable request topic" );
            Script::FCallArena Arena;
            return Codec->Request( Bus, InTopic, Runtime::FBusRequestContext{ .Caller = "Test" }, InPayload, Arena );
        }

        [[nodiscard]] Script::FValue RequestLiteral ( const FStringView InTopic, const FStringView InPayload )
        {
            auto Reply = Request( InTopic, Script::ParseLiteral( InPayload ) );
            LUMEN_CHECK_MSG( Reply.HasValue(), Reply.HasValue() ? "" : Reply.Error().Message.c_str() );
            return std::move( *Reply );
        }

        Runtime::FEngineBus Bus;
        Runtime::FEngineConfig Config;
        TSharedPtr<Filesystem::FMemoryFileSystem> FileSystem = MakeShared<Filesystem::FMemoryFileSystem>();
        Runtime::FEngineShaderModule Shader{ Bus, MakeShaderConfig( FileSystem ) };
        Runtime::FEngineRendererModule Renderer{ Bus, Config };
        Runtime::FEngineApplicationModule Application{ Bus };
        Runtime::FEngineWorldModule World{ Bus };
        Runtime::FEngineInputModule Input{ Bus, Config };
        Runtime::FEngineOrbitModule Orbit{ Bus, Config };
        Runtime::FEngineEnvironmentModule Environment{ Bus };
    };

    /* */

    [[nodiscard]] Script::TScriptResult<Script::FValue>
    CallMethod ( const Script::FValue &InObject, const FStringView InMethod, const TSpan<const Script::FValue> InArguments )
    {
        const TSharedPtr<Script::FScriptObject> Object = Script::FindObject( InObject );
        LUMEN_CHECK_MSG( Object.IsValid(), "not a script object" );
        for ( const Script::FMethod &Method : Object->GetType().Methods )
        {
            if ( Method.Name == InMethod )
            {
                return Method.Invoke( Object->GetInstance(), InArguments );
            }
        }
        LUMEN_CHECK_MSG( false, "no such method" );
        return Script::FValue::MakeNull();
    }

    /* */

    [[nodiscard]] Script::FValue MakeWorld ( FBridgeFixture &InFixture )
    {
        return InFixture.RequestLiteral( "World.Create", R"({"MaxActors":8,"Rendering":{"TransformCapacity":8,"MeshCapacity":1,)"
                                                         R"("CameraCapacity":2,"LightCapacity":2}})" );
    }

} // namespace

LUMEN_INTEGRATION_TEST( ScriptBridge, EveryProviderTopicIsListedWithASchema )
{
    if constexpr ( not Runtime::bWithScriptBridge )
    {
        return;
    }
    FBridgeFixture Fixture;
    const TVector<Runtime::FBusScriptTopic> Listed = Fixture.Bus.ListScriptTopics();

    constexpr FStringView Expected[] = {
        "Shader.Load",
        "Renderer.CreateGeometry",
        "Renderer.CreatePrimitive",
        "Renderer.CreateMaterial",
        "Renderer.OpenSession",
        "Renderer.Resize",
        "Renderer.FrameCompleted",
        "Renderer.AssetFailed",
        "World.Create",
        "World.TickFailed",
        "World.UnregisterOwner",
        "World.GetStatistics",
        "Input.Capture",
        "Input.ReleaseCapture",
        "Input.CaptureChanged",
        "Input.RegisterAxis",
        "Input.RegisterButton",
        "Input.UnregisterOwner",
        "Input.KeyDown",
        "Input.KeyUp",
        "Input.Text",
        "Input.MouseMove",
        "Input.MouseDown",
        "Input.MouseUp",
        "Input.MouseWheel",
        "Input.FocusChanged",
        "Orbit.Create",
        "Orbit.Reset",
        "Environment.Create",
        "Environment.Drive",
        "Environment.Reset",
        "Environment.RenderStateChanged",
    };
    for ( const FStringView Name : Expected )
    {
        const Bool bListed = Algo::AnyOf( Listed, [Name] ( const Runtime::FBusScriptTopic &InTopic ) noexcept
        {
            return InTopic.Name == Name;
        } );
        LUMEN_CHECK_MSG( bListed, FString( Name ).c_str() );
    }
    for ( const Runtime::FBusScriptTopic &Topic : Listed )
    {
        const Script::FValue Schema = Topic.Codec->Schema();
        LUMEN_CHECK_MSG( Schema.Find( "Type" ) != nullptr, Topic.Name.c_str() );
    }
}

/* */

LUMEN_INTEGRATION_TEST( ScriptBridge, ARequestByNameReturnsALeaseReleasedWithTheValue )
{
    if constexpr ( not Runtime::bWithScriptBridge )
    {
        return;
    }
    FBridgeFixture Fixture;
    Script::FValue Geometry = Fixture.RequestLiteral( "Renderer.CreatePrimitive", R"({"Shape":"Box","Size":[1,1,1]})" );

    const TSharedPtr<Script::FScriptObject> Object = Script::FindObject( Geometry );
    LUMEN_CHECK_TRUE( Object.IsValid() );
    LUMEN_CHECK_TRUE( Object->GetType().Name == "Geometry" );
    LUMEN_CHECK_TRUE( CallMethod( Geometry, "IsValid", {} )->bBoolean );

    /* The document node was the only other holder: dropping it leaves the lease to this test alone. */
    Geometry = Script::FValue::MakeNull();
    LUMEN_CHECK_EQ( Object.GetSharedReferenceCount(), 1ULL );

    const auto Refused = Fixture.Request( "Renderer.CreatePrimitive", Script::ParseLiteral( R"({"Size":[1,"wide",1]})" ) );
    LUMEN_CHECK_HAS_ERROR( Refused );
    LUMEN_CHECK_MSG( Refused.Error().Message.find( "Size[1]" ) != FString::npos, Refused.Error().Message.c_str() );
}

/* */

LUMEN_INTEGRATION_TEST( ScriptBridge, ACommandIsSentByNameWithAWeakReferenceToALease )
{
    if constexpr ( not Runtime::bWithScriptBridge )
    {
        return;
    }
    FBridgeFixture Fixture;
    const Script::FValue World = MakeWorld( Fixture );

    Script::FValue OrbitDesc = Script::FValue::MakeObject();
    OrbitDesc.Append( "World", World );
    auto Orbit = Fixture.Request( "Orbit.Create", OrbitDesc );
    LUMEN_CHECK_MSG( Orbit.HasValue(), Orbit.HasValue() ? "" : Orbit.Error().Message.c_str() );

    const Runtime::FBusScriptCodec *const Reset = Fixture.Bus.FindScriptTopic( "Orbit.Reset" );
    LUMEN_CHECK_TRUE( Reset != nullptr and Reset->Send != nullptr );
    Script::FValue Request = Script::FValue::MakeObject();
    Request.Append( "Target", *Orbit );
    Script::FCallArena Arena;
    LUMEN_CHECK_HAS_VALUE( Reset->Send( Fixture.Bus, "Orbit.Reset", Request, Arena ) );
    LUMEN_CHECK_EQ( Fixture.Bus.GetDroppedCommandCount( "Orbit.Reset" ), 0ULL );
}

/* */

LUMEN_INTEGRATION_TEST( ScriptBridge, AReentrantCommandSendReportsTheOuterDelivery )
{
    if constexpr ( not Runtime::bWithScriptBridge )
    {
        return;
    }
    Runtime::FEngineBus Bus;
    Runtime::TBusCommandTopic<FProbePing> Topic{ .Name = "Tests.ReentrantCommand" };
    Bus.Advertise( Topic, "Producer" );

    const Runtime::FBusScriptCodec *const Codec = Bus.FindScriptTopic( Topic.Name );
    LUMEN_CHECK_TRUE( Codec != nullptr and Codec->Send != nullptr );

    struct FReentrantState final
    {
        Runtime::FEngineBus *Bus              = nullptr;
        const Runtime::FBusScriptCodec *Codec = nullptr;
        FStringView TopicName;
        FSubscription *Inner                    = nullptr;
        FSubscription *Outer                    = nullptr;
        Script::TScriptResult<void> InnerResult = MakeUnexpected( Script::FScriptError{} );
        Bool bInnerCalled                       = false;

        static void OnCommand ( void *const InContext, const FProbePing & ) noexcept
        {
            FReentrantState &Self = *static_cast<FReentrantState *>( InContext );
            Self.Inner->Reset();
            Self.Outer->Reset();
            const Script::FValue Payload = Script::ToValue( FProbePing{ .Strength = 2.0F } );
            Script::FCallArena Arena;
            Self.InnerResult  = Self.Codec->Send( *Self.Bus, Self.TopicName, Payload, Arena );
            Self.bInnerCalled = true;
        }
    };

    FSubscription OuterSubscription;
    FSubscription InnerSubscription =
        Bus.Subscribe( Topic,
                       TDelegateCallback<const FProbePing &>{ .Context = nullptr,
                                                              .Function =
                                                                  +[] ( void *, const FProbePing & ) noexcept
    {
    } },
                       "Inner" );
    FReentrantState State{
        .Bus = &Bus, .Codec = Codec, .TopicName = Topic.Name, .Inner = &InnerSubscription, .Outer = &OuterSubscription };
    OuterSubscription = Bus.Subscribe(
        Topic, TDelegateCallback<const FProbePing &>{ .Context = &State, .Function = &FReentrantState::OnCommand }, "Outer" );

    const Script::FValue Payload = Script::ToValue( FProbePing{ .Strength = 1.0F } );
    Script::FCallArena Arena;
    const auto OuterResult = Codec->Send( Bus, Topic.Name, Payload, Arena );

    LUMEN_CHECK_TRUE( State.bInnerCalled );
    LUMEN_CHECK_HAS_VALUE( OuterResult );
    LUMEN_CHECK_HAS_ERROR( State.InnerResult );
    LUMEN_CHECK_TRUE( State.InnerResult.Error().Code == Script::EScriptErrorCode::Unavailable );
    LUMEN_CHECK_EQ( Bus.GetDroppedCommandCount( Topic.Name ), 1ULL );
}

/* */

LUMEN_INTEGRATION_TEST( ScriptBridge, ARequestTransportFailureKeepsTheBusDiagnostic )
{
    if constexpr ( not Runtime::bWithScriptBridge )
    {
        return;
    }
    Runtime::FEngineBus Bus;
    Runtime::TBusRequestTopic<FProbePing, Int32> Topic{ .Name = "Tests.MismatchedRequest" };
    FSubscription First = Bus.Respond( Topic, [] ( const Runtime::FBusRequestContext &, const FProbePing & ) noexcept -> Int32
    {
        return 1;
    }, "First" );
    LUMEN_CHECK_TRUE( First.IsValid() );

    Runtime::TBusRequestTopic<FProbePing, Float64> Conflicting{ .Name = "Tests.MismatchedRequest" };
    FSubscription Second =
        Bus.Respond( Conflicting, [] ( const Runtime::FBusRequestContext &, const FProbePing & ) noexcept -> Float64
    {
        return 2.0;
    }, "Second" );
    LUMEN_CHECK_FALSE( Second.IsValid() );

    const Runtime::FBusScriptCodec *const Codec = Bus.FindScriptTopic( Topic.Name );
    LUMEN_CHECK_TRUE( Codec != nullptr and Codec->Request != nullptr );

    const Script::FValue Payload = Script::ToValue( FProbePing{} );
    Script::FCallArena Arena;
    const auto Reply = Codec->Request( Bus, Topic.Name, Runtime::FBusRequestContext{}, Payload, Arena );

    LUMEN_CHECK_HAS_ERROR( Reply );
    LUMEN_CHECK_TRUE( Reply.Error().Message.find( "Tests.MismatchedRequest" ) != FString::npos );
    LUMEN_CHECK_TRUE( Reply.Error().Message.find( "does not match" ) != FString::npos );
    LUMEN_CHECK_TRUE( Reply.Error().Message.find( "no responder" ) == FString::npos );
}

/* */

LUMEN_INTEGRATION_TEST( ScriptBridge, AnEventIsObservedByNameUntilTheSubscriptionDies )
{
    if constexpr ( not Runtime::bWithScriptBridge )
    {
        return;
    }
    FBridgeFixture Fixture;
    const Runtime::FBusScriptCodec *const Codec = Fixture.Bus.FindScriptTopic( "Renderer.FrameCompleted" );
    LUMEN_CHECK_TRUE( Codec != nullptr and Codec->Subscribe != nullptr );

    TSharedPtr<FRecordingCallable> Callable = MakeShared<FRecordingCallable>();
    auto Subscribed =
        Codec->Subscribe( Fixture.Bus, "Renderer.FrameCompleted", "Test", StaticCastSharedPtr<Script::ICallable>( Callable ) );
    LUMEN_CHECK_HAS_VALUE( Subscribed );
    Runtime::FScriptSubscription Subscription = std::move( *Subscribed );

    const UInt32 Before = Callable->Calls;
    Fixture.Bus.Publish( Topics::Renderer::FrameCompleted, FRenderFrameStatus{} );
    LUMEN_CHECK_EQ( Callable->Calls, Before + 1U );
    LUMEN_CHECK_TRUE( Callable->Last.Kind == Parser::EValueKind::Object );

    /* A callback may end its own subscription. */
    Callable->DropOnCall = &Subscription;
    Fixture.Bus.Publish( Topics::Renderer::FrameCompleted, FRenderFrameStatus{} );
    Fixture.Bus.Publish( Topics::Renderer::FrameCompleted, FRenderFrameStatus{} );
    LUMEN_CHECK_EQ( Callable->Calls, Before + 2U );
}

/* */

LUMEN_INTEGRATION_TEST( ScriptBridge, AWorldSpawnsByNameAndItsActorTakesListedMessages )
{
    if constexpr ( not Runtime::bWithScriptBridge )
    {
        return;
    }
    FBridgeFixture Fixture;
    FProbeModule Probe( Fixture.Bus );
    LUMEN_CHECK_HAS_VALUE( Probe.OnStart() );

    const Script::FValue World    = MakeWorld( Fixture );
    const Script::FValue Geometry = Fixture.RequestLiteral( "Renderer.CreatePrimitive", R"({"Shape":"Box"})" );
    const Script::FValue Material = Fixture.RequestLiteral( "Renderer.CreateMaterial", R"({"Shader":"TriangleGame/Triangle"})" );

    Script::FValue Mesh = Script::FValue::MakeObject();
    Mesh.Append( "Geometry", Geometry );
    Mesh.Append( "Material", Material );
    Script::FValue Options = Script::FValue::MakeObject();
    Options.Append( "Mesh", Mesh );

    const Script::FValue Static[] = { Script::FValue::MakeString( "staticactor" ), Options };
    const auto Spawned            = CallMethod( World, "Spawn", Static );
    LUMEN_CHECK_MSG( Spawned.HasValue(), Spawned.HasValue() ? "" : Spawned.Error().Message.c_str() );

    const Script::FValue Unknown[] = { Script::FValue::MakeString( "Nothing" ), Script::FValue::MakeNull() };
    const auto Missing             = CallMethod( World, "Spawn", Unknown );
    LUMEN_CHECK_HAS_ERROR( Missing );
    LUMEN_CHECK_TRUE( Missing.Error().Message.find( "Probe" ) != FString::npos );

    const Script::FValue ProbeArguments[] = { Script::FValue::MakeString( "Probe" ), Script::FValue::MakeNull() };
    const auto Actor                      = CallMethod( World, "Spawn", ProbeArguments );
    LUMEN_CHECK_MSG( Actor.HasValue(), Actor.HasValue() ? "" : Actor.Error().Message.c_str() );

    LastPingStrength              = 0.0F;
    const Script::FValue Listed[] = { Script::FValue::MakeString( "probe.ping" ), Script::ParseLiteral( R"({"Strength":4})" ) };
    LUMEN_CHECK_HAS_VALUE( CallMethod( *Actor, "Post", Listed ) );

    const Script::FValue Unlisted[] = { Script::FValue::MakeString( "Probe.Pong" ), Script::FValue::MakeNull() };
    const auto Refused              = CallMethod( *Actor, "Post", Unlisted );
    LUMEN_CHECK_HAS_ERROR( Refused );
    LUMEN_CHECK_TRUE( Refused.Error().Message.find( "Probe.Ping" ) != FString::npos );

    Fixture.Bus.Publish( Topics::Frame::Update, Runtime::FBusFrameTick{} );
    LUMEN_CHECK_EQ( LastPingStrength, 4.0F );

    const TSharedPtr<Script::FScriptObject> Object = Script::FindObject( World );
    auto *const ScriptWorld                        = static_cast<FScriptWorld *>( Object->GetInstance() );
    FWorld *const WorldPtr                         = Runtime::Internal::FWorldServiceTestAccess::GetWorld( *ScriptWorld->Owner );
    LUMEN_CHECK_TRUE( WorldPtr->SwapRenderSnapshotReadBuffers() );
    LUMEN_CHECK_EQ( WorldPtr->GetRenderSnapshot().Meshes.size(), 1ULL );

    const Script::FValue EmptyMesh[] = { *Actor, Script::FValue::MakeObject() };
    const auto BadAttach             = CallMethod( World, "AttachMesh", EmptyMesh );
    LUMEN_CHECK_HAS_ERROR( BadAttach );
    LUMEN_CHECK_TRUE( BadAttach.Error().Code == Script::EScriptErrorCode::InvalidArguments );

    LUMEN_CHECK_HAS_VALUE( CallMethod( World, "Close", {} ) );
    const auto ClosedPost = CallMethod( *Actor, "Post", Listed );
    LUMEN_CHECK_HAS_ERROR( ClosedPost );
    LUMEN_CHECK_TRUE( ClosedPost.Error().Code == Script::EScriptErrorCode::Unavailable );
}

LUMEN_INTEGRATION_TEST( ScriptBridge, AGuestControlsASharedWorldButDoesNotCloseIt )
{
    if constexpr ( not Runtime::bWithScriptBridge )
    {
        return;
    }
    FBridgeFixture Fixture;
    const Script::FValue Owned = MakeWorld( Fixture );

    Script::FValue Share = Script::FValue::MakeObject();
    Share.Append( "Name", Script::FValue::MakeString( "Main" ) );
    Share.Append( "World", Owned );
    LUMEN_CHECK_HAS_VALUE( Fixture.Request( "World.Share", Share ) );

    const Script::FValue Found    = Fixture.RequestLiteral( "World.Find", R"({"Name":"main"})" );
    const Script::FValue Static[] = { Script::FValue::MakeString( "StaticActor" ), Script::FValue::MakeNull() };
    const auto Spawned            = CallMethod( Found, "Spawn", Static );
    LUMEN_CHECK_HAS_VALUE( Spawned );

    const auto Closed = CallMethod( Found, "Close", {} );
    LUMEN_CHECK_HAS_ERROR( Closed );
    LUMEN_CHECK_TRUE( Closed.Error().Code == Script::EScriptErrorCode::PermissionDenied );

    const Script::FValue Actor[] = { *Spawned };
    LUMEN_CHECK_HAS_VALUE( CallMethod( Found, "DestroyActor", Actor ) );
    const auto Again = CallMethod( Found, "DestroyActor", Actor );
    LUMEN_CHECK_HAS_ERROR( Again );
    LUMEN_CHECK_TRUE( Again.Error().Code == Script::EScriptErrorCode::UnknownName );
}

} // namespace Lumen
