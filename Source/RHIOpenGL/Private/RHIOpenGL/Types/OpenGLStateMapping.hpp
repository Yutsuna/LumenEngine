/**
 * @file OpenGLStateMapping.hpp
 * @brief Maps portable fixed-function state onto OpenGL enumerators.
 */

#pragma once

#include <RHI/Pipelines/RHIPrimitiveTopology.hpp>
#include <RHI/Resources/RHISamplerDesc.hpp>

#include <RHIOpenGL/Loader/GLSpec.hpp>

#include <Templates/Optional.hpp>

namespace Lumen
{

namespace RHIOpenGL
{

    /** @return The GL comparison of a portable one, shared by samplers, depth tests and stencil tests. */
    [[nodiscard]] constexpr GLenum MapOpenGLCompareFunction ( RHI::ERHICompareFunction InFunction ) noexcept;

    /** @return The GL primitive of a topology, or an empty optional for patches: no tessellation stage exists. */
    [[nodiscard]] constexpr TOptional<GLenum> MapOpenGLTopology ( RHI::ERHIPrimitiveTopology InTopology ) noexcept;

} // namespace RHIOpenGL

} // namespace Lumen

#include "Inline/OpenGLStateMapping.inl"
