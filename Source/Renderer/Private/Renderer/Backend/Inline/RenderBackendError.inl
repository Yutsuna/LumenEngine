/**
 * @file RenderBackendError.inl
 * @brief Inline implementation of the backend error helpers.
 */

#pragma once

#include <Renderer/Backend/RenderBackendError.hpp>
#include <Renderer/Execution/RenderErrorConversion.hpp>

/**
 * Public
 */

inline Lumen::FRenderExtensionError Lumen::RecordError ( const Lumen::FStringView InMessage ) noexcept
{
    return { .Code = Lumen::ERenderExtensionErrorCode::RecordFailed, .Message = Lumen::FString( InMessage ) };
}

/* */

inline Lumen::FRenderExtensionError Lumen::RecordError ( RHI::FRHIError &&InError ) noexcept
{
    FRenderExtensionError Result{ .Code = ERenderExtensionErrorCode::RecordFailed, .Message = std::move( InError.Message ) };
    RenderErrorConversionDetail::AppendRHIContext( Result.Message, InError );
    return Result;
}

/* */

inline Lumen::FRenderExtensionError Lumen::RecordError ( const RHI::FRHIError &InError ) noexcept
{
    FRenderExtensionError Result{ .Code = ERenderExtensionErrorCode::RecordFailed, .Message = InError.Message };
    RenderErrorConversionDetail::AppendRHIContext( Result.Message, InError );
    return Result;
}
