/**
 * @file RenderExecutionError.hpp
 * @brief Shared error construction for execution-side components.
 */

#pragma once

#include <Renderer/Execution/RenderFrameTypes.hpp>
#include <Templates/Unexpected.hpp>

namespace Lumen
{

/** @brief Creation-time RHI failure for component factories. */
[[nodiscard]] TUnexpected<ERendererError> RenderCreationFailed () noexcept;

/* */

/** @brief Record/submit-time RHI failure for frame components. */
[[nodiscard]] TUnexpected<ERendererError> RenderRHIError () noexcept;

} // namespace Lumen

#include "Inline/RenderExecutionError.inl"
