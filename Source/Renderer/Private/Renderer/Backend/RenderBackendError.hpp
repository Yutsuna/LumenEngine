/**
 * @file RenderBackendError.hpp
 * @brief Defines the render backend error types.
 */

#pragma once

#include <Renderer/Execution/RendererError.hpp>
#include <String/StringView.hpp>

namespace Lumen
{

/**
 * @brief Creates a feature error with the given message.
 */
FRenderExtensionError FeatureError ( const FStringView InMessage ) noexcept;

/**
 * @brief Creates a record error with the given message.
 */
FRenderExtensionError RecordError ( const FStringView InMessage ) noexcept;

} // namespace Lumen

#include "Inline/RenderBackendError.inl"
