/**
 * @file RendererError.inl
 * @brief Inline implementation of RendererError.hpp
 */

#pragma once

#include <Renderer/Execution/RendererError.hpp>

/**
 * Public
 */

inline Lumen::FRenderExtensionExpected Lumen::RenderFailure ( ERenderExtensionErrorCode InCode, FString InMessage ) noexcept
{
    return MakeUnexpected<FRenderExtensionError>( { .Code = InCode, .Message = std::move( InMessage ) } );
}

inline Lumen::FRenderExtensionExpected Lumen::MakeRenderInvalidDesc ( FString InMessage ) noexcept
{
    return RenderFailure( ERenderExtensionErrorCode::InvalidDesc, std::move( InMessage ) );
}

inline Lumen::FRenderExtensionExpected Lumen::MakeRenderCreationFailed ( FString InMessage ) noexcept
{
    return RenderFailure( ERenderExtensionErrorCode::CreationFailed, std::move( InMessage ) );
}

inline Lumen::FRenderExtensionExpected Lumen::MakeRenderRecordFailed ( FString InMessage ) noexcept
{
    return RenderFailure( ERenderExtensionErrorCode::RecordFailed, std::move( InMessage ) );
}

inline Lumen::FRenderExtensionExpected Lumen::MakeRenderCapabilityUnsupported ( FString InMessage ) noexcept
{
    return RenderFailure( ERenderExtensionErrorCode::CapabilityUnsupported, std::move( InMessage ) );
}
