/**
 * @file RenderErrorConversion.inl
 * @brief Inline overloads for `ConvertError` for Renderer errors.
 */

#pragma once

#include <Renderer/Execution/RenderErrorConversion.hpp>

/**
 * Public
 */

inline Lumen::FRendererError Lumen::ConvertError ( Internal::TErrorTag<FRendererError> LUMEN_UNUSED InTag,
                                                   RHI::FRHIError &&InError ) noexcept
{
    FRendererError Result{ .Code = Internal::MapRHIErrorCode( InError.Code ), .Message = std::move( InError.Message ) };
    Internal::AppendRHIContext( Result.Message, InError );
    return Result;
}

/* */

inline Lumen::FRendererError Lumen::ConvertError ( Internal::TErrorTag<FRendererError> LUMEN_UNUSED InTag,
                                                   const RHI::FRHIError &InError ) noexcept
{
    FRendererError Result{ .Code = Internal::MapRHIErrorCode( InError.Code ), .Message = InError.Message };
    Internal::AppendRHIContext( Result.Message, InError );
    return Result;
}

/* */

inline Lumen::FRendererError Lumen::ConvertError ( Internal::TErrorTag<FRendererError> LUMEN_UNUSED InTag,
                                                   const FRenderError &InError ) noexcept
{
    return { .Code = ERendererError::GraphFailed, .Message = Internal::RenderErrorMessage( InError ) };
}

/* */

inline Lumen::FRendererError Lumen::ConvertError ( Internal::TErrorTag<FRendererError> LUMEN_UNUSED InTag,
                                                   const ERenderProxyError InError ) noexcept
{
    switch ( InError )
    {
    case ERenderProxyError::InvalidDesc:
        return { .Code = ERendererError::InvalidDesc, .Message = "Invalid render proxy snapshot." };
    case ERenderProxyError::CapacityExceeded:
        return { .Code = ERendererError::CapacityExceeded, .Message = "Render proxy capacity exceeded." };
    }
    return { .Code = ERendererError::RHIError, .Message = "Unknown render proxy error." };
}

/* */

inline Lumen::FRendererError Lumen::ConvertError ( Internal::TErrorTag<FRendererError> LUMEN_UNUSED InTag,
                                                   const ERenderExecutorError InError ) noexcept
{
    switch ( InError )
    {
    case ERenderExecutorError::InvalidCapacity:
        return { .Code = ERendererError::InvalidDesc, .Message = "Invalid render executor command capacity." };
    case ERenderExecutorError::AlreadyRunning:
        return { .Code = ERendererError::AlreadyRunning, .Message = "Render executor is already running." };
    case ERenderExecutorError::NotRunning:
        return { .Code = ERendererError::NotRunning, .Message = "Render executor is not running." };
    case ERenderExecutorError::QueueFull:
        return { .Code = ERendererError::QueueFull, .Message = "Render executor command queue is full." };
    case ERenderExecutorError::QueueCreationFailed:
        return { .Code = ERendererError::RHICreationFailed, .Message = "Render executor queue creation failed." };
    case ERenderExecutorError::ThreadCreationFailed:
        return { .Code = ERendererError::ExecutorFailed, .Message = "Render executor thread creation failed." };
    }
    return { .Code = ERendererError::ExecutorFailed, .Message = "Unknown render executor error." };
}

/* */

inline Lumen::ERenderExecutorError Lumen::ConvertError ( Internal::TErrorTag<ERenderExecutorError> LUMEN_UNUSED InTag,
                                                         const Thread::EMPSCQueueError InError ) noexcept
{
    switch ( InError )
    {
    case Thread::EMPSCQueueError::InvalidCapacity:
    case Thread::EMPSCQueueError::AlreadyInitialized:
        return ERenderExecutorError::InvalidCapacity;
    case Thread::EMPSCQueueError::NotInitialized:
        return ERenderExecutorError::NotRunning;
    case Thread::EMPSCQueueError::OutOfMemory:
        return ERenderExecutorError::QueueCreationFailed;
    case Thread::EMPSCQueueError::QueueFull:
        return ERenderExecutorError::QueueFull;
    }
    return ERenderExecutorError::QueueCreationFailed;
}

/* */

inline Lumen::FRenderExtensionError Lumen::ConvertError ( Internal::TErrorTag<FRenderExtensionError> LUMEN_UNUSED InTag,
                                                          RHI::FRHIError &&InError ) noexcept
{
    FRenderExtensionError Result{ .Code    = Internal::MapRHIToExtensionCode( InError.Code ),
                                  .Message = std::move( InError.Message ) };
    Internal::AppendRHIContext( Result.Message, InError );
    return Result;
}

/* */

inline Lumen::FRenderExtensionError Lumen::ConvertError ( Internal::TErrorTag<FRenderExtensionError> LUMEN_UNUSED InTag,
                                                          const RHI::FRHIError &InError ) noexcept
{
    FRenderExtensionError Result{ .Code = Internal::MapRHIToExtensionCode( InError.Code ), .Message = InError.Message };
    Internal::AppendRHIContext( Result.Message, InError );
    return Result;
}

/* */

inline Lumen::FRenderExtensionError Lumen::ConvertError ( Internal::TErrorTag<FRenderExtensionError> LUMEN_UNUSED InTag,
                                                          const FRenderError &InError ) noexcept
{
    return { .Code = ERenderExtensionErrorCode::CreationFailed, .Message = Internal::RenderErrorMessage( InError ) };
}

/* */

inline Lumen::FRendererError Lumen::ConvertError ( Internal::TErrorTag<FRendererError> LUMEN_UNUSED InTag,
                                                   FRenderExtensionError &&InError ) noexcept
{
    ERendererError Code = ERendererError::RHIError;
    switch ( InError.Code )
    {
    case ERenderExtensionErrorCode::InvalidDesc:
        Code = ERendererError::InvalidDesc;
        break;
    case ERenderExtensionErrorCode::CreationFailed:
        Code = ERendererError::RHICreationFailed;
        break;
    case ERenderExtensionErrorCode::RecordFailed:
        Code = ERendererError::RHIError;
        break;
    case ERenderExtensionErrorCode::CapabilityUnsupported:
        Code = ERendererError::CapabilityUnsupported;
        break;
    }
    return { .Code = Code, .Message = std::move( InError.Message ) };
}

/* */

inline Lumen::FRendererError Lumen::ConvertError ( Internal::TErrorTag<FRendererError> LUMEN_UNUSED InTag,
                                                   const FRenderExtensionError &InError ) noexcept
{
    ERendererError Code = ERendererError::RHIError;
    switch ( InError.Code )
    {
    case ERenderExtensionErrorCode::InvalidDesc:
        Code = ERendererError::InvalidDesc;
        break;
    case ERenderExtensionErrorCode::CreationFailed:
        Code = ERendererError::RHICreationFailed;
        break;
    case ERenderExtensionErrorCode::RecordFailed:
        Code = ERendererError::RHIError;
        break;
    case ERenderExtensionErrorCode::CapabilityUnsupported:
        Code = ERendererError::CapabilityUnsupported;
        break;
    }
    return { .Code = Code, .Message = InError.Message };
}

/**
 * Private
 */

inline Lumen::ERendererError Lumen::Internal::MapRHIErrorCode ( const RHI::ERHIErrorCode InCode ) noexcept
{
    switch ( InCode )
    {
    case RHI::ERHIErrorCode::InvalidArgument:
    case RHI::ERHIErrorCode::ValidationFailed:
        return ERendererError::InvalidDesc;
    case RHI::ERHIErrorCode::Unsupported:
        return ERendererError::CapabilityUnsupported;
    case RHI::ERHIErrorCode::OutOfMemory:
        return ERendererError::CapacityExceeded;
    case RHI::ERHIErrorCode::OutOfDate:
        return ERendererError::SwapchainOutOfDate;
    case RHI::ERHIErrorCode::InvalidState:
    case RHI::ERHIErrorCode::DeviceLost:
    case RHI::ERHIErrorCode::DeviceClosed:
    case RHI::ERHIErrorCode::Timeout:
    case RHI::ERHIErrorCode::NotFound:
    case RHI::ERHIErrorCode::AlreadyExists:
    case RHI::ERHIErrorCode::CorruptedData:
    case RHI::ERHIErrorCode::BackendFailure:
    case RHI::ERHIErrorCode::InternalFailure:
        return ERendererError::RHIError;
    }
    return ERendererError::RHIError;
}

/* */

inline void Lumen::Internal::AppendRHIContext ( FString &InOutMessage, const RHI::FRHIError &InError ) noexcept
{
    if ( InError.Condition != RHI::ERHIErrorCondition::None )
    {
        InOutMessage += " [condition=";
        InOutMessage += ToString( static_cast<UInt64>( InError.Condition ) );
        InOutMessage += ']';
    }
    if ( InError.NativeCode )
    {
        InOutMessage += " [native=";
        InOutMessage += ToString( static_cast<Int64>( *InError.NativeCode ) );
        InOutMessage += ']';
    }
}

/* */

inline const Lumen::AnsiChar *Lumen::Internal::RenderErrorCodeName ( const ERenderErrorCode InCode ) noexcept
{
    switch ( InCode )
    {
    case ERenderErrorCode::CapacityExceeded:
        return "CapacityExceeded";
    case ERenderErrorCode::InvalidResourceHandle:
        return "InvalidResourceHandle";
    case ERenderErrorCode::InvalidPassHandle:
        return "InvalidPassHandle";
    case ERenderErrorCode::InvalidResourceDescriptor:
        return "InvalidResourceDescriptor";
    case ERenderErrorCode::InvalidAccess:
        return "InvalidAccess";
    case ERenderErrorCode::AmbiguousWrite:
        return "AmbiguousWrite";
    case ERenderErrorCode::DependencyCycle:
        return "DependencyCycle";
    case ERenderErrorCode::ReadBeforeWrite:
        return "ReadBeforeWrite";
    case ERenderErrorCode::ExportNotProduced:
        return "ExportNotProduced";
    case ERenderErrorCode::InvalidState:
        return "InvalidState";
    case ERenderErrorCode::InvalidQueue:
        return "InvalidQueue";
    case ERenderErrorCode::InvalidInitialQueue:
        return "InvalidInitialQueue";
    case ERenderErrorCode::InvalidTransition:
        return "InvalidTransition";
    case ERenderErrorCode::UnsupportedQueueTransfer:
        return "UnsupportedQueueTransfer";
    case ERenderErrorCode::InvalidTransientBatch:
        return "InvalidTransientBatch";
    case ERenderErrorCode::ResourceTypeMismatch:
        return "ResourceTypeMismatch";
    case ERenderErrorCode::ResourceCulled:
        return "ResourceCulled";
    case ERenderErrorCode::TransientResourceNotBound:
        return "TransientResourceNotBound";
    case ERenderErrorCode::TransitionOutOfRange:
        return "TransitionOutOfRange";
    case ERenderErrorCode::GraphAlreadyCompiled:
        return "GraphAlreadyCompiled";
    }
    return "Unknown";
}

/* */

inline Lumen::FString Lumen::Internal::RenderErrorMessage ( const FRenderError &InError ) noexcept
{
    FString Message = "Render graph error ";
    Message += RenderErrorCodeName( InError.Code );
    Message += " (pass=";
    Message += ToString( static_cast<UInt64>( InError.PassOrdinal ) );
    Message += ", resource=";
    Message += ToString( static_cast<UInt64>( InError.ResourceIndex ) );
    Message += ", related=";
    Message += ToString( static_cast<UInt64>( InError.RelatedPassOrdinal ) );
    Message += ')';
    return Message;
}

/* */

inline Lumen::ERenderExtensionErrorCode Lumen::Internal::MapRHIToExtensionCode ( const RHI::ERHIErrorCode InCode ) noexcept
{
    switch ( InCode )
    {
    case RHI::ERHIErrorCode::InvalidArgument:
    case RHI::ERHIErrorCode::ValidationFailed:
        return ERenderExtensionErrorCode::InvalidDesc;
    case RHI::ERHIErrorCode::Unsupported:
        return ERenderExtensionErrorCode::CapabilityUnsupported;
    case RHI::ERHIErrorCode::OutOfDate:
        return ERenderExtensionErrorCode::RecordFailed;
    case RHI::ERHIErrorCode::InvalidState:
    case RHI::ERHIErrorCode::OutOfMemory:
    case RHI::ERHIErrorCode::DeviceLost:
    case RHI::ERHIErrorCode::DeviceClosed:
    case RHI::ERHIErrorCode::Timeout:
    case RHI::ERHIErrorCode::NotFound:
    case RHI::ERHIErrorCode::AlreadyExists:
    case RHI::ERHIErrorCode::CorruptedData:
    case RHI::ERHIErrorCode::BackendFailure:
    case RHI::ERHIErrorCode::InternalFailure:
        return ERenderExtensionErrorCode::CreationFailed;
    }
    return ERenderExtensionErrorCode::CreationFailed;
}
