/**
 * @file ShaderUniformBlock.hpp
 * @brief Reflects GLSL structs and uniform-block members using checked std140 layout arithmetic.
 */

#pragma once

#include <Core/CoreDefinitions.hpp>

#include <Templates/Expected.hpp>
#include <Templates/Map.hpp>
#include <Templates/Optional.hpp>

#include <ShaderCompiler/Parser/ShaderStd140.hpp>
#include <ShaderCompiler/ShaderCompilerTypes.hpp>

namespace Lumen
{

/**
 * @brief Collects std140 layouts for GLSL `struct Name { ... };` declarations visible in InSource.
 */
[[nodiscard]] TMap<FString, FStd140Layout> CollectDeclaredStructLayouts ( FStringView InSource ) noexcept;

/**
 * @brief Reflects one uniform block and returns the offset of its closing brace.
 */
[[nodiscard]] TExpected<USize, FShaderCompileError>
ReflectShaderUniformBlock ( FStringView InSource,
                            USize InBrace,
                            FStringView InBlockName,
                            TOptional<UInt32> InBinding,
                            UInt32 InBufferIndex,
                            FShaderParameterMap &OutParameters,
                            FShaderResourceTable &OutResources,
                            FStringView InInlineBlockName                 = "LumenForward",
                            const TMap<FString, FStd140Layout> *InStructs = nullptr ) noexcept;

} // namespace Lumen
