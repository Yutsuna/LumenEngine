/**
 * @file ShaderReflectionParsing.hpp
 * @brief Shared lexical helpers for GLSL reflection declarations.
 */

#pragma once

#include <Core/CoreDefinitions.hpp>

#include <String/StringView.hpp>
#include <Templates/Optional.hpp>

namespace Lumen
{

/** @brief Reads a GLSL type name after any precision qualifiers. */
[[nodiscard]] FStringView ReadShaderTypeName ( FStringView InSource, USize &InOutOffset ) noexcept;

/** @brief Reads an exact binding layout key; absent and malformed values both yield an empty value. */
[[nodiscard]] TOptional<UInt32> ParseShaderBindingSlot ( FStringView InQualifier ) noexcept;

} // namespace Lumen
