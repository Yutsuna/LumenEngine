/**
 * @file RenderBackendError.hpp
 * @brief Defines the render backend error helpers.
 */

#pragma once

#include <Renderer/Execution/RendererError.hpp>

#include <RHI/Types/RHIError.hpp>
#include <String/StringView.hpp>

namespace Lumen
{

/** @brief Creates a record-phase extension error from a local diagnostic message. */
FRenderExtensionError RecordError ( const FStringView InMessage ) noexcept;

/** @brief Wraps an RHI record failure as a `RecordFailed` extension error, preserving its message and context. */
FRenderExtensionError RecordError ( RHI::FRHIError &&InError ) noexcept;

/** @brief Wraps an RHI record failure as a `RecordFailed` extension error, preserving its message and context. */
FRenderExtensionError RecordError ( const RHI::FRHIError &InError ) noexcept;

} // namespace Lumen

#include "Inline/RenderBackendError.inl"
