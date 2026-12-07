/**
 * @file RenderExecutionError.inl
 * @brief
 */

/**
 * @file RenderExecutionError.hpp
 * @brief Shared error construction for execution-side components.
 */

#pragma once

#include <Renderer/Execution/RenderExecutionError.hpp>

/**
 * Public
 */

inline Lumen::TUnexpected<Lumen::ERendererError> Lumen::RenderCreationFailed () noexcept
{
    return MakeUnexpected( ERendererError::RHICreationFailed );
}

/* */

inline Lumen::TUnexpected<Lumen::ERendererError> Lumen::RenderRHIError () noexcept
{
    return MakeUnexpected( ERendererError::RHIError );
}
