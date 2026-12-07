/**
 * @file
 */

#pragma once

#include <Renderer/Backend/RenderBackendError.hpp>

/**
 * Public
 */

Lumen::FRenderExtensionError FeatureError ( const Lumen::FStringView InMessage ) noexcept
{
    return { .Code = Lumen::ERenderExtensionErrorCode::CreationFailed, .Message = Lumen::FString( InMessage ) };
}

/* */

Lumen::FRenderExtensionError RecordError ( const Lumen::FStringView InMessage ) noexcept
{
    return { .Code = Lumen::ERenderExtensionErrorCode::RecordFailed, .Message = Lumen::FString( InMessage ) };
}
