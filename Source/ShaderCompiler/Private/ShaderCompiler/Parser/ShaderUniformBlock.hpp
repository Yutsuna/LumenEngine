/**
 * @file ShaderUniformBlock.hpp
 * @brief Reflects GLSL uniform-block members using checked std140 layout arithmetic.
 */

#pragma once

#include <Core/CoreDefinitions.hpp>

#include <Templates/Expected.hpp>

#include <ShaderCompiler/ShaderCompilerTypes.hpp>

namespace Lumen
{

/** @brief Reflects one uniform block and returns the offset of its closing brace. */
[[nodiscard]] TExpected<USize, FShaderCompileError> ReflectShaderUniformBlock ( FStringView InSource,
                                                                                USize InBrace,
                                                                                FStringView InBlockName,
                                                                                UInt32 InBufferIndex,
                                                                                FShaderParameterMap &OutParameters,
                                                                                FShaderResourceTable &OutResources ) noexcept;

} // namespace Lumen
