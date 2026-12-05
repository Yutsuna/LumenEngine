/**
 * @file ShaderParsing.hpp
 * @brief Shared lexical helpers for GLSL preprocessing and reflection.
 */

#pragma once

#include <String/StringView.hpp>
#include <Templates/Optional.hpp>

namespace Lumen
{

/**
 * @struct FShaderDirective
 * @brief Directive name and arguments parsed from one sanitized GLSL line.
 */
struct FShaderDirective final
{
    FStringView Name;
    FStringView Arguments;
};

/**
 * @brief Parses "# name arguments"; non-directives and malformed names return an empty value.
 *        #directive ...
 */
[[nodiscard]] TOptional<FShaderDirective> ParseShaderDirective ( FStringView InLine ) noexcept;

/**
 * @brief True when InText only holds whitespace and comments (directive tail).
 *        // or comment blocks
 *
 */
[[nodiscard]] Bool IsShaderTrivia ( FStringView InText ) noexcept;

/**
 * @brief Returns the quoted/bracketed target of an #include directive; trailing comments are allowed.
 *        #include ""
 *        #include <>
 */
[[nodiscard]] TOptional<FStringView> ParseShaderInclude ( const FShaderDirective &InDirective ) noexcept;

/**
 * @brief True for pragma which the GLSL driver ignores.
 *        #pragma once
 */
[[nodiscard]] Bool IsShaderPragmaOnce ( const FShaderDirective &InDirective ) noexcept;

} // namespace Lumen
