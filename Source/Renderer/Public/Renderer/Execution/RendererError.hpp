/**
 * @file RendererError.hpp
 * @brief Define Renderer module Errors.
 */

#pragma once

#include <String/String.hpp>
#include <Templates/Expected.hpp>

namespace Lumen
{

/**
 * @enum ERenderExtensionErrorCode
 * @brief Stable failure categories crossing the feature boundary.
 */
enum class ERenderExtensionErrorCode : UInt8
{
    InvalidDesc,
    CreationFailed,
    RecordFailed,
    CapabilityUnsupported,
};

/**
 * @struct FRenderExtensionError
 * @brief Structured, backend-independent feature failure.
 */
struct FRenderExtensionError final
{
    ERenderExtensionErrorCode Code = ERenderExtensionErrorCode::InvalidDesc;
    FString Message;
};

/** @brief Result of a void feature operation. */
using FRenderExtensionExpected = TExpected<void, FRenderExtensionError>;

/** @brief Result of a feature operation producing a value. */
template <typename TType> using TRenderExtensionExpected = TExpected<TType, FRenderExtensionError>;

/* */

[[nodiscard]] FRenderExtensionExpected RenderFailure ( ERenderExtensionErrorCode InCode, FString InMessage ) noexcept;
[[nodiscard]] FRenderExtensionExpected MakeRenderInvalidDesc ( FString InMessage ) noexcept;
[[nodiscard]] FRenderExtensionExpected MakeRenderCreationFailed ( FString InMessage ) noexcept;
[[nodiscard]] FRenderExtensionExpected MakeRenderRecordFailed ( FString InMessage ) noexcept;
[[nodiscard]] FRenderExtensionExpected MakeRenderCapabilityUnsupported ( FString InMessage ) noexcept;

/* */

} // namespace Lumen

#include "Inline/RendererError.inl"
