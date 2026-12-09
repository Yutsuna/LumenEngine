/**
 * @file ShaderReflectionParsing.hpp
 * @brief Shared lexical helpers for GLSL reflection declarations.
 */

#pragma once

#include <Core/CoreDefinitions.hpp>

#include <String/String.hpp>
#include <String/StringView.hpp>
#include <Templates/Map.hpp>
#include <Templates/Optional.hpp>

namespace Lumen
{

/** @brief Reads a GLSL type name after any precision qualifiers. */
[[nodiscard]] FStringView ReadShaderTypeName ( FStringView InSource, USize &InOutOffset ) noexcept;

/**
 * @brief Reads an exact layout key (`binding`, `location`); absent and malformed values both yield an empty value.
 * @details A value written as a plain object-like macro name is resolved through InDefines
 *          (the `#define NAME <decimal>` lines of the preprocessed source, which is how the
 *          engine header names its attribute locations); unknown names stay unresolved.
 */
[[nodiscard]] TOptional<UInt32>
ParseShaderLayoutSlot ( FStringView InQualifier, FStringView InKey, const TMap<FString, UInt32> &InDefines ) noexcept;

} // namespace Lumen
