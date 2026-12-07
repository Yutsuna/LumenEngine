/**
 * @file RenderBackendError.inl
 * @brief Inline implementation of the backend error helpers.
 */

#pragma once

#include <Renderer/Backend/RenderBackendError.hpp>

/**
 * Public
 */

inline Lumen::FRenderExtensionError Lumen::FeatureError ( const Lumen::FStringView InMessage ) noexcept
{
    return { .Code = Lumen::ERenderExtensionErrorCode::CreationFailed, .Message = Lumen::FString( InMessage ) };
}

/* */

inline Lumen::FRenderExtensionError Lumen::RecordError ( const Lumen::FStringView InMessage ) noexcept
{
    return { .Code = Lumen::ERenderExtensionErrorCode::RecordFailed, .Message = Lumen::FString( InMessage ) };
}
