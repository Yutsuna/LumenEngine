/**
 * @file ShaderPrelude.hpp
 * @brief Version hoisting and deterministic define block injected before the root source.
 */

#pragma once

#include <ShaderCompiler/ShaderCompilerTypes.hpp>

namespace Lumen
{

/**
 * @struct FShaderPrelude
 * @brief The prelude text and whether the root actually declared a #version.
 */
struct FShaderPrelude final
{
    FString Source;
    Bool bHasVersion = false;
};

/**
 * @brief Builds the prelude: the root's first #version followed by name-sorted #defines.
 *
 * @param InRootSource Normalized root source text.
 * @param InEnvironment Compiler environment holding the definitions.
 * @return The prelude source and the presence of a #version directive.
 */
[[nodiscard]] FShaderPrelude BuildShaderPrelude ( FStringView InRootSource,
                                                  const FShaderCompilerEnvironment &InEnvironment ) noexcept;

} // namespace Lumen
