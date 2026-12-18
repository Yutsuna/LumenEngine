/**
 * @file RuntimeErrorConversionTests.cpp
 * @brief Functional tests for `FRuntimeError` conversions, `CallService` flattening and discard logging.
 */

#include <Engine/EngineBus.hpp>
#include <Engine/EngineModule.hpp>
#include <Errors/RuntimeErrorConversion.hpp>
#include <Logging/Logger.hpp>
#include <Tests/UnitTest.hpp>

namespace Lumen
{

namespace
{
    LUMEN_LOG_DEFINE_CATEGORY( ConversionTestLog, "RuntimeErrorConversionTests" );

    inline constexpr Runtime::TBusRequestTopic<Int32, TExpected<Int32, EOrbitControllerError>> OrbitTopic{ .Name =
                                                                                                               "Tests.Orbit" };
    inline constexpr Runtime::TBusRequestTopic<Int32, TExpected<Int32, EOrbitControllerError>> OrbitFailTopic{
        .Name = "Tests.OrbitFail" };
    inline constexpr Runtime::TBusRequestTopic<Int32, TExpected<void, EOrbitControllerError>> OrbitVoidTopic{
        .Name = "Tests.OrbitVoid" };
    inline constexpr Runtime::TBusRequestTopic<Int32, TExpected<Int32, Runtime::FRuntimeError>> InnerTopic{ .Name =
                                                                                                                "Tests.Inner" };
    inline constexpr Runtime::TBusRequestTopic<Int32, TExpected<Int32, EOrbitControllerError>> MissingTopic{
        .Name = "Tests.Missing" };

    class FCallServiceProbe final : public Runtime::FEngineModule
    {
    public:

        explicit FCallServiceProbe ( Runtime::FEngineBus &InBus ) noexcept : FEngineModule( InBus, "CallServiceProbe" )
        {
            /* */
        }

        template <typename TRequest, typename TReplyValue, typename EReply>
        [[nodiscard]] Runtime::TRuntimeResult<TReplyValue>
        Call ( const Runtime::TBusRequestTopic<TRequest, TExpected<TReplyValue, EReply>> &InTopic,
               const TRequest &InRequest ) noexcept
        {
            return CallService( InTopic, InRequest );
        }

    protected:

        [[nodiscard]] Runtime::TRuntimeResult<void> OnStartImpl () noexcept override
        {
            return {};
        }
    };

    [[nodiscard]] TExpected<void, EOrbitControllerError> FailOrbit () noexcept
    {
        return MakeUnexpected( EOrbitControllerError::SnapshotFailed );
    }

    [[nodiscard]] Runtime::TRuntimeResult<void> PropagateOrbitFailure () noexcept
    {
        LUMEN_TRY( FailOrbit() );
        return {};
    }
} // namespace

LUMEN_TEST( ConvertError_BusError, MapsBothValuesToDistinctWiringErrors )
{
    const Runtime::FRuntimeError NoResponder =
        ConvertError( Internal::TErrorTag<Runtime::FRuntimeError>{}, Runtime::EBusError::NoResponder );
    const Runtime::FRuntimeError PayloadMismatch =
        ConvertError( Internal::TErrorTag<Runtime::FRuntimeError>{}, Runtime::EBusError::PayloadMismatch );

    LUMEN_CHECK_EQ( NoResponder.Code, Runtime::ERuntimeErrorCode::WiringError );
    LUMEN_CHECK_EQ( PayloadMismatch.Code, Runtime::ERuntimeErrorCode::WiringError );
    LUMEN_CHECK_FALSE( NoResponder.Message.empty() );
    LUMEN_CHECK_FALSE( PayloadMismatch.Message.empty() );
    LUMEN_CHECK_TRUE( NoResponder.Message != PayloadMismatch.Message );
}

LUMEN_TEST( ConvertError_ActorSpawnError, MapsEveryCategoryWithoutCollapsingToUnknown )
{
    LUMEN_CHECK_EQ( ConvertError( Internal::TErrorTag<Runtime::FRuntimeError>{}, EActorSpawnError::RegistryExhausted ).Code,
                    Runtime::ERuntimeErrorCode::OutOfMemory );
    LUMEN_CHECK_EQ( ConvertError( Internal::TErrorTag<Runtime::FRuntimeError>{}, EActorSpawnError::RegistrationFailed ).Code,
                    Runtime::ERuntimeErrorCode::ServiceUnavailable );
    LUMEN_CHECK_EQ( ConvertError( Internal::TErrorTag<Runtime::FRuntimeError>{}, EActorSpawnError::WorldCapacityExceeded ).Code,
                    Runtime::ERuntimeErrorCode::OutOfMemory );
    LUMEN_CHECK_EQ( ConvertError( Internal::TErrorTag<Runtime::FRuntimeError>{}, EActorSpawnError::DeferredQueueFull ).Code,
                    Runtime::ERuntimeErrorCode::ServiceUnavailable );
    LUMEN_CHECK_EQ( ConvertError( Internal::TErrorTag<Runtime::FRuntimeError>{}, EActorSpawnError::WorldClosed ).Code,
                    Runtime::ERuntimeErrorCode::InvalidState );
    LUMEN_CHECK_EQ(
        ConvertError( Internal::TErrorTag<Runtime::FRuntimeError>{}, EActorSpawnError::SpatialRegistrationFailed ).Code,
        Runtime::ERuntimeErrorCode::OutOfMemory );

    const Runtime::FRuntimeError Converted =
        ConvertError( Internal::TErrorTag<Runtime::FRuntimeError>{}, EActorSpawnError::WorldCapacityExceeded );
    LUMEN_CHECK_TRUE( Converted.Message.find( "capacity exceeded" ) != FString::npos );
}

LUMEN_TEST( ConvertError_SpatialRegistryError, MapsCapacityExceeded )
{
    const Runtime::FRuntimeError Converted =
        ConvertError( Internal::TErrorTag<Runtime::FRuntimeError>{}, ESpatialRegistryError::CapacityExceeded );

    LUMEN_CHECK_EQ( Converted.Code, Runtime::ERuntimeErrorCode::OutOfMemory );
    LUMEN_CHECK_TRUE( Converted.Message.find( "capacity exceeded" ) != FString::npos );
}

LUMEN_TEST( ConvertError_OrbitControllerError, MapsEveryCategory )
{
    LUMEN_CHECK_EQ( ConvertError( Internal::TErrorTag<Runtime::FRuntimeError>{}, EOrbitControllerError::InvalidAspectRatio ).Code,
                    Runtime::ERuntimeErrorCode::InvalidState );
    LUMEN_CHECK_EQ( ConvertError( Internal::TErrorTag<Runtime::FRuntimeError>{}, EOrbitControllerError::SpawnFailed ).Code,
                    Runtime::ERuntimeErrorCode::ServiceUnavailable );
    LUMEN_CHECK_EQ(
        ConvertError( Internal::TErrorTag<Runtime::FRuntimeError>{}, EOrbitControllerError::TransformRegistrationFailed ).Code,
        Runtime::ERuntimeErrorCode::ServiceUnavailable );
    LUMEN_CHECK_EQ(
        ConvertError( Internal::TErrorTag<Runtime::FRuntimeError>{}, EOrbitControllerError::CameraRegistrationFailed ).Code,
        Runtime::ERuntimeErrorCode::ServiceUnavailable );
    LUMEN_CHECK_EQ( ConvertError( Internal::TErrorTag<Runtime::FRuntimeError>{}, EOrbitControllerError::SnapshotFailed ).Code,
                    Runtime::ERuntimeErrorCode::ServiceUnavailable );

    const Runtime::FRuntimeError Converted =
        ConvertError( Internal::TErrorTag<Runtime::FRuntimeError>{}, EOrbitControllerError::SnapshotFailed );
    LUMEN_CHECK_TRUE( Converted.Message.find( "render snapshot" ) != FString::npos );
}

LUMEN_TEST( ConvertError_WorldIngressError, MapsEveryCategory )
{
    LUMEN_CHECK_EQ( ConvertError( Internal::TErrorTag<Runtime::FRuntimeError>{}, EWorldIngressError::CapacityExceeded ).Code,
                    Runtime::ERuntimeErrorCode::OutOfMemory );
    LUMEN_CHECK_EQ( ConvertError( Internal::TErrorTag<Runtime::FRuntimeError>{}, EWorldIngressError::FrameOrderViolation ).Code,
                    Runtime::ERuntimeErrorCode::InvalidState );

    const Runtime::FRuntimeError Converted =
        ConvertError( Internal::TErrorTag<Runtime::FRuntimeError>{}, EWorldIngressError::CapacityExceeded );
    LUMEN_CHECK_TRUE( Converted.Message.find( "capacity exceeded" ) != FString::npos );
}

LUMEN_TEST( ConvertError_RendererError, MovesAndCopiesTheDiagnosticMessage )
{
    FRendererError Source{ .Code = ERendererError::QueueFull, .Message = "executor queue is full (test)" };

    const Runtime::FRuntimeError Copied = ConvertError( Internal::TErrorTag<Runtime::FRuntimeError>{}, Source );
    LUMEN_CHECK_EQ( Copied.Code, Runtime::ERuntimeErrorCode::ServiceUnavailable );
    LUMEN_CHECK_TRUE( Copied.Message == "QueueFull: executor queue is full (test)" );
    LUMEN_CHECK_TRUE( Source.Message == "executor queue is full (test)" );

    const Runtime::FRuntimeError Moved = ConvertError( Internal::TErrorTag<Runtime::FRuntimeError>{}, std::move( Source ) );
    LUMEN_CHECK_EQ( Moved.Code, Runtime::ERuntimeErrorCode::ServiceUnavailable );
    LUMEN_CHECK_TRUE( Moved.Message == "QueueFull: executor queue is full (test)" );
}

LUMEN_TEST( LumenExpect_RuntimeConversion, PropagatesOrbitErrorIntoFRuntimeError )
{
    const Runtime::TRuntimeResult<void> Result = PropagateOrbitFailure();

    LUMEN_CHECK_HAS_ERROR( Result );
    LUMEN_CHECK_EQ( Result.Error().Code, Runtime::ERuntimeErrorCode::ServiceUnavailable );
    LUMEN_CHECK_TRUE( Result.Error().Message.find( "render snapshot" ) != FString::npos );
}

LUMEN_TEST( CallService_RuntimeConversion, ReturnsSuccessValues )
{
    Runtime::FEngineBus Bus;
    FCallServiceProbe Probe{ Bus };

    FSubscription Responder = Bus.Respond(
        OrbitTopic,
        [] ( const Runtime::FBusRequestContext &, const Int32 &InValue ) noexcept -> TExpected<Int32, EOrbitControllerError>
    {
        return InValue * 2;
    }, "Doubler" );
    FSubscription VoidResponder =
        Bus.Respond( OrbitVoidTopic,
                     [] ( const Runtime::FBusRequestContext &, const Int32 & ) noexcept -> TExpected<void, EOrbitControllerError>
    {
        return {};
    }, "Notifier" );

    const Runtime::TRuntimeResult<Int32> Doubled = Probe.Call( OrbitTopic, 21 );
    LUMEN_CHECK_HAS_VALUE( Doubled );
    LUMEN_CHECK_EQ( *Doubled, 42 );

    const Runtime::TRuntimeResult<void> Notified = Probe.Call( OrbitVoidTopic, 9 );
    LUMEN_CHECK_HAS_VALUE( Notified );
}

LUMEN_TEST( CallService_RuntimeConversion, ConvertsInnerServiceFailure )
{
    Runtime::FEngineBus Bus;
    FCallServiceProbe Probe{ Bus };

    FSubscription FailingResponder =
        Bus.Respond( OrbitFailTopic,
                     [] ( const Runtime::FBusRequestContext &, const Int32 & ) noexcept -> TExpected<Int32, EOrbitControllerError>
    {
        return MakeUnexpected( EOrbitControllerError::SnapshotFailed );
    }, "FailingOrbit" );
    FSubscription InnerResponder = Bus.Respond(
        InnerTopic, [] ( const Runtime::FBusRequestContext &, const Int32 & ) noexcept -> TExpected<Int32, Runtime::FRuntimeError>
    {
        return MakeUnexpected<Runtime::FRuntimeError>( { .Stage   = Runtime::ERuntimeStage::Init,
                                                         .Code    = Runtime::ERuntimeErrorCode::PlatformInitializationFailed,
                                                         .Message = "inner boom (test)" } );
    }, "FailingInner" );

    const Runtime::TRuntimeResult<Int32> OrbitResult = Probe.Call( OrbitFailTopic, 1 );
    LUMEN_CHECK_HAS_ERROR( OrbitResult );
    LUMEN_CHECK_EQ( OrbitResult.Error().Code, Runtime::ERuntimeErrorCode::ServiceUnavailable );
    LUMEN_CHECK_TRUE( OrbitResult.Error().Message.find( "render snapshot" ) != FString::npos );

    const Runtime::TRuntimeResult<Int32> InnerResult = Probe.Call( InnerTopic, 1 );
    LUMEN_CHECK_HAS_ERROR( InnerResult );
    LUMEN_CHECK_EQ( InnerResult.Error().Code, Runtime::ERuntimeErrorCode::PlatformInitializationFailed );
    LUMEN_CHECK_TRUE( InnerResult.Error().Message == "inner boom (test)" );
}

LUMEN_TEST( CallService_RuntimeConversion, NamesTheTopicOnTransportFailure )
{
    Runtime::FEngineBus Bus;
    FCallServiceProbe Probe{ Bus };

    const Runtime::TRuntimeResult<Int32> Result = Probe.Call( MissingTopic, 1 );

    LUMEN_CHECK_HAS_ERROR( Result );
    LUMEN_CHECK_EQ( Result.Error().Code, Runtime::ERuntimeErrorCode::WiringError );
    LUMEN_CHECK_TRUE( Result.Error().Message.find( "Tests.Missing" ) != FString::npos );
}

LUMEN_TEST( LogDiscard_RuntimeConversion, DescribesEnumAndStructuredErrors )
{
    const FStringView EnumText = Runtime::DescribeDiscardedError( EWorldIngressError::CapacityExceeded );
    LUMEN_CHECK_TRUE( EnumText == "CapacityExceeded" );

    const Runtime::FRuntimeError Structured{ .Stage   = Runtime::ERuntimeStage::Init,
                                             .Code    = Runtime::ERuntimeErrorCode::InvalidState,
                                             .Message = "discarded boom (test)" };
    const FStringView StructText = Runtime::DescribeDiscardedError( Structured );
    LUMEN_CHECK_TRUE( StructText == "discarded boom (test)" );

    const TExpected<void, EWorldIngressError> FailedIngress = MakeUnexpected( EWorldIngressError::CapacityExceeded );
    LUMEN_LOG_DISCARD( ConversionTestLog, FailedIngress, "Orbit journal append rejected" );
}

LUMEN_TEST( ConvertError_ShaderCompileError, FoldsDiagnosticsAndMapsCode )
{
    FShaderCompileError Source = MakeShaderError( EShaderIssueCode::SourceNotFound, "Shader source was not found: " );
    Source.Message.append( "Missing.vert" );
    Source.Diagnostics.push_back( MakeShaderDiagnostic( EShaderDiagnosticSeverity::Error, EShaderIssueCode::SourceNotFound,
                                                        "include failed (test)", "Shaders/Missing.vert", 3U ) );

    const Runtime::FRuntimeError Converted = ConvertError( Internal::TErrorTag<Runtime::FRuntimeError>{}, std::move( Source ) );
    LUMEN_CHECK_EQ( Converted.Stage, Runtime::ERuntimeStage::Init );
    LUMEN_CHECK_EQ( Converted.Code, Runtime::ERuntimeErrorCode::ServiceUnavailable );
    LUMEN_CHECK_TRUE( Converted.Message.find( "InvalidDesc" ) != FString::npos );
    LUMEN_CHECK_TRUE( Converted.Message.find( "Missing.vert" ) != FString::npos );
    LUMEN_CHECK_TRUE( Converted.Message.find( "Shaders/Missing.vert:3: include failed (test)" ) != FString::npos );
}

LUMEN_TEST( ConvertError_ScriptError, CrossesBothWaysKeepingTheMessage )
{
    const Script::FScriptError Interactive{ .Code = Script::EScriptErrorCode::Unavailable, .Message = "No session." };
    const Runtime::FRuntimeError Engine = ConvertError( Internal::TErrorTag<Runtime::FRuntimeError>{}, Interactive );
    LUMEN_CHECK_EQ( Engine.Code, Runtime::ERuntimeErrorCode::ServiceUnavailable );
    LUMEN_CHECK_TRUE( Engine.Message == "No session." );

    const Script::FScriptError Answered = ConvertError( Internal::TErrorTag<Script::FScriptError>{}, Engine );
    LUMEN_CHECK_TRUE( Answered.Code == Script::EScriptErrorCode::Unavailable );
    LUMEN_CHECK_TRUE( Answered.Message == "No session." );
}

LUMEN_TEST( ConvertError_WorldErrors, MapsEveryCategoryWithoutCollapsingToRejected )
{
    const auto ToScript = [] ( auto InError ) noexcept -> Script::FScriptError
    {
        return ConvertError( Internal::TErrorTag<Script::FScriptError>{}, InError );
    };

    LUMEN_CHECK_TRUE( ToScript( EWorldRenderContentError::WorldClosed ).Code == Script::EScriptErrorCode::Unavailable );
    LUMEN_CHECK_TRUE( ToScript( EWorldRenderContentError::UnknownActor ).Code == Script::EScriptErrorCode::UnknownName );
    LUMEN_CHECK_TRUE( ToScript( EWorldRenderContentError::NotSpatial ).Code == Script::EScriptErrorCode::Rejected );
    LUMEN_CHECK_TRUE( ToScript( EWorldRenderContentError::InvalidGeometry ).Code == Script::EScriptErrorCode::InvalidArguments );
    LUMEN_CHECK_TRUE( ToScript( EWorldRenderContentError::CapacityExceeded ).Code == Script::EScriptErrorCode::BudgetExceeded );

    LUMEN_CHECK_TRUE( ToScript( EActorDestroyError::InvalidActor ).Code == Script::EScriptErrorCode::InvalidArguments );
    LUMEN_CHECK_TRUE( ToScript( EActorDestroyError::UnknownActor ).Code == Script::EScriptErrorCode::UnknownName );
    LUMEN_CHECK_TRUE( ToScript( EActorDestroyError::ActorRetiring ).Code == Script::EScriptErrorCode::Rejected );
    LUMEN_CHECK_TRUE( ToScript( EActorDestroyError::DeferredQueueFull ).Code == Script::EScriptErrorCode::BudgetExceeded );
    LUMEN_CHECK_TRUE( ToScript( EActorDestroyError::PartitionJournalFull ).Code == Script::EScriptErrorCode::BudgetExceeded );
    LUMEN_CHECK_TRUE( ToScript( EActorDestroyError::WorldClosed ).Code == Script::EScriptErrorCode::Unavailable );

    LUMEN_CHECK_TRUE( ToScript( EWorldPostError::InvalidHandle ).Code == Script::EScriptErrorCode::Unavailable );
    LUMEN_CHECK_TRUE( ToScript( EWorldPostError::WorldClosed ).Code == Script::EScriptErrorCode::Unavailable );
    LUMEN_CHECK_TRUE( ToScript( EWorldPostError::CapacityExceeded ).Code == Script::EScriptErrorCode::BudgetExceeded );
    LUMEN_CHECK_TRUE( ToScript( EWorldPostError::FrameOrderViolation ).Code == Script::EScriptErrorCode::Rejected );

    LUMEN_CHECK_FALSE( ToScript( EWorldRenderContentError::UnknownActor ).Message.empty() );
    LUMEN_CHECK_FALSE( ToScript( EWorldPostError::WorldClosed ).Message.empty() );
}

} // namespace Lumen
