/**
 * @file RuntimeErrorConversion.inl
 * @brief Inline implementation of the `FRuntimeError` cross-layer conversions.
 */

#pragma once

#include <Concepts/ConvertibleTo.hpp>
#include <Errors/RuntimeErrorConversion.hpp>

/**
 * Public
 */

inline Lumen::Runtime::FRuntimeError Lumen::Runtime::ConvertError ( Lumen::Internal::TErrorTag<FRuntimeError> LUMEN_UNUSED InTag,
                                                                    EBusError InError ) noexcept
{
    switch ( InError )
    {
    case EBusError::NoResponder:
        return {
            .Stage = ERuntimeStage::Init, .Code = ERuntimeErrorCode::WiringError, .Message = "Bus request has no responder." };
    case EBusError::PayloadMismatch:
        return { .Stage   = ERuntimeStage::Init,
                 .Code    = ERuntimeErrorCode::WiringError,
                 .Message = "Bus request payload does not match the topic contract." };
    }
    return { .Stage = ERuntimeStage::Init, .Code = ERuntimeErrorCode::WiringError, .Message = "Unknown bus transport error." };
}

/* */

inline Lumen::Runtime::FRuntimeError Lumen::Runtime::ConvertError ( Lumen::Internal::TErrorTag<FRuntimeError> LUMEN_UNUSED InTag,
                                                                    EActorSpawnError InError ) noexcept
{
    switch ( InError )
    {
    case EActorSpawnError::RegistryExhausted:
        return { .Stage   = ERuntimeStage::Init,
                 .Code    = ERuntimeErrorCode::OutOfMemory,
                 .Message = "Actor spawn failed: registry exhausted." };
    case EActorSpawnError::RegistrationFailed:
        return { .Stage   = ERuntimeStage::Init,
                 .Code    = ERuntimeErrorCode::ServiceUnavailable,
                 .Message = "Actor spawn failed: actor registration failed." };
    case EActorSpawnError::WorldCapacityExceeded:
        return { .Stage   = ERuntimeStage::Init,
                 .Code    = ERuntimeErrorCode::OutOfMemory,
                 .Message = "Actor spawn failed: world capacity exceeded." };
    case EActorSpawnError::DeferredQueueFull:
        return { .Stage   = ERuntimeStage::Init,
                 .Code    = ERuntimeErrorCode::ServiceUnavailable,
                 .Message = "Actor spawn failed: deferred destruction queue full." };
    case EActorSpawnError::WorldClosed:
        return { .Stage   = ERuntimeStage::Init,
                 .Code    = ERuntimeErrorCode::InvalidState,
                 .Message = "Actor spawn failed: world is closed." };
    case EActorSpawnError::SpatialRegistrationFailed:
        return { .Stage   = ERuntimeStage::Init,
                 .Code    = ERuntimeErrorCode::OutOfMemory,
                 .Message = "Actor spawn failed: spatial registry capacity exceeded." };
    case EActorSpawnError::InvalidSpawnDesc:
        return { .Stage   = ERuntimeStage::Init,
                 .Code    = ERuntimeErrorCode::InvalidState,
                 .Message = "Actor spawn failed: spawn descriptor rejected." };
    case EActorSpawnError::MeshCapacityExceeded:
        return { .Stage   = ERuntimeStage::Init,
                 .Code    = ERuntimeErrorCode::OutOfMemory,
                 .Message = "Actor spawn failed: mesh attachment capacity exceeded." };
    }
    return { .Stage   = ERuntimeStage::Init,
             .Code    = ERuntimeErrorCode::ServiceUnavailable,
             .Message = "Actor spawn failed: unknown spawn error." };
}

/* */

inline Lumen::Runtime::FRuntimeError Lumen::Runtime::ConvertError ( Lumen::Internal::TErrorTag<FRuntimeError> LUMEN_UNUSED InTag,
                                                                    ESpatialRegistryError InError ) noexcept
{
    switch ( InError )
    {
    case ESpatialRegistryError::CapacityExceeded:
        return { .Stage   = ERuntimeStage::Init,
                 .Code    = ERuntimeErrorCode::OutOfMemory,
                 .Message = "Spatial registration failed: registry capacity exceeded." };
    }
    return { .Stage   = ERuntimeStage::Init,
             .Code    = ERuntimeErrorCode::OutOfMemory,
             .Message = "Spatial registration failed: unknown registry error." };
}

/* */

inline Lumen::Runtime::FRuntimeError Lumen::Runtime::ConvertError ( Lumen::Internal::TErrorTag<FRuntimeError> LUMEN_UNUSED InTag,
                                                                    EOrbitControllerError InError ) noexcept
{
    switch ( InError )
    {
    case EOrbitControllerError::InvalidAspectRatio:
        return { .Stage   = ERuntimeStage::Init,
                 .Code    = ERuntimeErrorCode::InvalidState,
                 .Message = "Orbit camera initialization failed: invalid aspect ratio." };
    case EOrbitControllerError::SpawnFailed:
        return { .Stage   = ERuntimeStage::Init,
                 .Code    = ERuntimeErrorCode::ServiceUnavailable,
                 .Message = "Orbit camera initialization failed: camera spawn failed." };
    case EOrbitControllerError::TransformRegistrationFailed:
        return { .Stage   = ERuntimeStage::Init,
                 .Code    = ERuntimeErrorCode::ServiceUnavailable,
                 .Message = "Orbit camera initialization failed: transform registration failed." };
    case EOrbitControllerError::CameraRegistrationFailed:
        return { .Stage   = ERuntimeStage::Init,
                 .Code    = ERuntimeErrorCode::ServiceUnavailable,
                 .Message = "Orbit camera initialization failed: camera registration failed." };
    case EOrbitControllerError::SnapshotFailed:
        return { .Stage   = ERuntimeStage::Init,
                 .Code    = ERuntimeErrorCode::ServiceUnavailable,
                 .Message = "Orbit camera initialization failed: render snapshot publication failed." };
    }
    return { .Stage   = ERuntimeStage::Init,
             .Code    = ERuntimeErrorCode::ServiceUnavailable,
             .Message = "Orbit camera initialization failed: unknown orbit error." };
}

/* */

inline Lumen::Runtime::FRuntimeError Lumen::Runtime::ConvertError ( Lumen::Internal::TErrorTag<FRuntimeError> LUMEN_UNUSED InTag,
                                                                    EWorldIngressError InError ) noexcept
{
    switch ( InError )
    {
    case EWorldIngressError::CapacityExceeded:
        return { .Stage   = ERuntimeStage::Update,
                 .Code    = ERuntimeErrorCode::OutOfMemory,
                 .Message = "World ingress journal append failed: journal capacity exceeded." };
    case EWorldIngressError::FrameOrderViolation:
        return { .Stage   = ERuntimeStage::Update,
                 .Code    = ERuntimeErrorCode::InvalidState,
                 .Message = "World ingress journal append failed: frame order violation." };
    }
    return { .Stage   = ERuntimeStage::Update,
             .Code    = ERuntimeErrorCode::InvalidState,
             .Message = "World ingress journal append failed: unknown ingress error." };
}

/* */

inline Lumen::Runtime::FRuntimeError Lumen::Runtime::ConvertError ( Lumen::Internal::TErrorTag<FRuntimeError> LUMEN_UNUSED InTag,
                                                                    FRendererError &&InError ) noexcept
{
    const FStringView CodeName = Lumen::Meta::EnumName( InError.Code );

    FString Message;
    Message.append( CodeName.data(), CodeName.size() );
    Message += ": ";
    Message += InError.Message;
    return { .Stage = ERuntimeStage::Init, .Code = ERuntimeErrorCode::ServiceUnavailable, .Message = std::move( Message ) };
}

/* */

inline Lumen::Runtime::FRuntimeError Lumen::Runtime::ConvertError ( Lumen::Internal::TErrorTag<FRuntimeError> LUMEN_UNUSED InTag,
                                                                    const FRendererError &InError ) noexcept
{
    const FStringView CodeName = Lumen::Meta::EnumName( InError.Code );

    FString Message;
    Message.append( CodeName.data(), CodeName.size() );
    Message += ": ";
    Message += InError.Message;
    return { .Stage = ERuntimeStage::Init, .Code = ERuntimeErrorCode::ServiceUnavailable, .Message = std::move( Message ) };
}

/* */

inline Lumen::Runtime::FRuntimeError Lumen::Runtime::ConvertError ( Lumen::Internal::TErrorTag<FRuntimeError> LUMEN_UNUSED InTag,
                                                                    Lumen::FShaderCompileError &&InError ) noexcept
{
    const FRenderExtensionError Extension =
        Lumen::ConvertError( Lumen::Internal::TErrorTag<FRenderExtensionError>{}, std::move( InError ) );

    const FStringView CodeName = Lumen::Meta::EnumName( Extension.Code );

    FString Message;
    Message.append( CodeName.data(), CodeName.size() );
    Message += ": ";
    Message += Extension.Message;
    return { .Stage = ERuntimeStage::Init, .Code = ERuntimeErrorCode::ServiceUnavailable, .Message = std::move( Message ) };
}

/* */

inline Lumen::Runtime::FRuntimeError Lumen::Runtime::ConvertError ( Lumen::Internal::TErrorTag<FRuntimeError> LUMEN_UNUSED InTag,
                                                                    const Lumen::FShaderCompileError &InError ) noexcept
{
    Lumen::FShaderCompileError Copy = InError;
    return Lumen::Runtime::ConvertError( Lumen::Internal::TErrorTag<FRuntimeError>{}, std::move( Copy ) );
}

/* */

inline Lumen::FRendererError Lumen::ConvertError ( Lumen::Internal::TErrorTag<FRendererError> LUMEN_UNUSED InTag,
                                                   Lumen::FShaderCompileError &&InError ) noexcept
{
    Lumen::FRenderExtensionError Extension =
        Lumen::ConvertError( Lumen::Internal::TErrorTag<Lumen::FRenderExtensionError>{}, std::move( InError ) );
    return { .Code = Lumen::ERendererError::ShaderFailed, .Message = std::move( Extension.Message ) };
}

/* */

inline Lumen::Script::FScriptError
Lumen::ConvertError ( Lumen::Internal::TErrorTag<Lumen::Script::FScriptError> LUMEN_UNUSED InTag,
                      const EWorldRenderContentError InError ) noexcept
{
    switch ( InError )
    {
    case EWorldRenderContentError::WorldClosed:
        return { .Code = Lumen::Script::EScriptErrorCode::Unavailable, .Message = "World mesh update failed: world is closed." };
    case EWorldRenderContentError::UnknownActor:
        return { .Code = Lumen::Script::EScriptErrorCode::UnknownName, .Message = "World mesh update failed: unknown actor." };
    case EWorldRenderContentError::NotSpatial:
        return { .Code    = Lumen::Script::EScriptErrorCode::Rejected,
                 .Message = "World mesh update failed: actor is not spatial." };
    case EWorldRenderContentError::InvalidGeometry:
        return { .Code    = Lumen::Script::EScriptErrorCode::InvalidArguments,
                 .Message = "World mesh update failed: invalid geometry handle." };
    case EWorldRenderContentError::CapacityExceeded:
        return { .Code    = Lumen::Script::EScriptErrorCode::BudgetExceeded,
                 .Message = "World mesh update failed: mesh attachment capacity exceeded." };
    }
    return { .Code = Lumen::Script::EScriptErrorCode::Rejected, .Message = "World mesh update failed: unknown error." };
}

/* */

inline Lumen::Script::FScriptError Lumen::ConvertError ( Internal::TErrorTag<Script::FScriptError> LUMEN_UNUSED InTag,
                                                         const EActorDestroyError InError ) noexcept
{
    switch ( InError )
    {
    case EActorDestroyError::InvalidActor:
        return { .Code = Script::EScriptErrorCode::InvalidArguments, .Message = "Actor destruction failed: invalid actor." };
    case EActorDestroyError::UnknownActor:
        return { .Code = Script::EScriptErrorCode::UnknownName, .Message = "Actor destruction failed: unknown actor." };
    case EActorDestroyError::ActorRetiring:
        return { .Code = Script::EScriptErrorCode::Rejected, .Message = "Actor destruction failed: already being destroyed." };
    case EActorDestroyError::DeferredQueueFull:
        return { .Code = Script::EScriptErrorCode::BudgetExceeded, .Message = "Actor destruction failed: deferred queue full." };
    case EActorDestroyError::PartitionJournalFull:
        return { .Code    = Script::EScriptErrorCode::BudgetExceeded,
                 .Message = "Actor destruction failed: partition journal full." };
    case EActorDestroyError::WorldClosed:
        return { .Code = Script::EScriptErrorCode::Unavailable, .Message = "Actor destruction failed: world is closed." };
    }
    return { .Code = Script::EScriptErrorCode::Rejected, .Message = "Actor destruction failed: unknown error." };
}

/* */

inline Lumen::Runtime::FRuntimeError Lumen::Runtime::ConvertError ( Lumen::Internal::TErrorTag<FRuntimeError> LUMEN_UNUSED InTag,
                                                                    Lumen::Runtime::FRuntimeError &&InError ) noexcept
{
    return std::move( InError );
}

/* */

inline Lumen::Runtime::FRuntimeError Lumen::Runtime::ConvertError ( Lumen::Internal::TErrorTag<FRuntimeError> LUMEN_UNUSED InTag,
                                                                    const Lumen::Runtime::FRuntimeError &InError ) noexcept
{
    return InError;
}

/* */

inline Lumen::Runtime::FRuntimeError Lumen::Runtime::ConvertError ( Lumen::Internal::TErrorTag<FRuntimeError> LUMEN_UNUSED InTag,
                                                                    Lumen::Script::FScriptError &&InError ) noexcept
{
    const auto Convert = [&InError] ( const ERuntimeErrorCode InCode ) noexcept -> FRuntimeError
    {
        return { .Stage = ERuntimeStage::Update, .Code = InCode, .Message = std::move( InError.Message ) };
    };

    switch ( InError.Code )
    {
    case Lumen::Script::EScriptErrorCode::UnknownName:
    case Lumen::Script::EScriptErrorCode::InvalidArguments:
    case Lumen::Script::EScriptErrorCode::TypeMismatch:
        return Convert( ERuntimeErrorCode::InvalidDesc );
    case Lumen::Script::EScriptErrorCode::ReadOnly:
    case Lumen::Script::EScriptErrorCode::RequiresRestart:
    case Lumen::Script::EScriptErrorCode::Rejected:
    case Lumen::Script::EScriptErrorCode::PermissionDenied:
    case Lumen::Script::EScriptErrorCode::BudgetExceeded:
        return Convert( ERuntimeErrorCode::InvalidState );
    case Lumen::Script::EScriptErrorCode::Collision:
        return Convert( ERuntimeErrorCode::WiringError );
    case Lumen::Script::EScriptErrorCode::Unavailable:
        return Convert( ERuntimeErrorCode::ServiceUnavailable );
    case Lumen::Script::EScriptErrorCode::RuntimeError:
        return Convert( ERuntimeErrorCode::Unknown );
    }
    return Convert( ERuntimeErrorCode::Unknown );
}

/* */

inline Lumen::Runtime::FRuntimeError Lumen::Runtime::ConvertError ( Lumen::Internal::TErrorTag<FRuntimeError> LUMEN_UNUSED InTag,
                                                                    const Lumen::Script::FScriptError &InError ) noexcept
{
    Lumen::Script::FScriptError Copy = InError;
    return Lumen::Runtime::ConvertError( Lumen::Internal::TErrorTag<FRuntimeError>{}, std::move( Copy ) );
}

/* */

inline Lumen::Script::FScriptError
Lumen::Runtime::ConvertError ( Lumen::Internal::TErrorTag<Lumen::Script::FScriptError> LUMEN_UNUSED InTag,
                               FRuntimeError &&InError ) noexcept
{
    const auto Convert = [&InError] ( const Lumen::Script::EScriptErrorCode InCode ) noexcept -> Lumen::Script::FScriptError
    {
        return { .Code = InCode, .Message = std::move( InError.Message ) };
    };

    switch ( InError.Code )
    {
    case ERuntimeErrorCode::InvalidDesc:
        return Convert( Lumen::Script::EScriptErrorCode::InvalidArguments );
    case ERuntimeErrorCode::InvalidState:
        return Convert( Lumen::Script::EScriptErrorCode::Rejected );
    case ERuntimeErrorCode::ServiceUnavailable:
    case ERuntimeErrorCode::WiringError:
    case ERuntimeErrorCode::PlatformInitializationFailed:
    case ERuntimeErrorCode::WindowCreationFailed:
        return Convert( Lumen::Script::EScriptErrorCode::Unavailable );
    case ERuntimeErrorCode::None:
    case ERuntimeErrorCode::OutOfMemory:
    case ERuntimeErrorCode::Unknown:
        return Convert( Lumen::Script::EScriptErrorCode::RuntimeError );
    }
    return Convert( Lumen::Script::EScriptErrorCode::RuntimeError );
}

/* */

inline Lumen::Script::FScriptError
Lumen::Runtime::ConvertError ( Lumen::Internal::TErrorTag<Lumen::Script::FScriptError> LUMEN_UNUSED InTag,
                               const FRuntimeError &InError ) noexcept
{
    FRuntimeError Copy = InError;
    return Lumen::Runtime::ConvertError( Lumen::Internal::TErrorTag<Lumen::Script::FScriptError>{}, std::move( Copy ) );
}

/* */

template <typename TErrorType>
inline Lumen::FStringView Lumen::Runtime::DescribeDiscardedError ( const TErrorType &InError ) noexcept
{
    if constexpr ( std::is_enum_v<TErrorType> )
    {
        return Lumen::Meta::EnumName( InError );
    }
    else if constexpr ( requires {
                            { InError.Message } -> Lumen::Concepts::CConvertibleTo<Lumen::FStringView>;
                        } )
    {
        return InError.Message;
    }
    else
    {
        return "<unprintable error>";
    }
}
