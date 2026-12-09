/**
 * @file ShaderUniformBlock.hpp
 * @brief Reflects GLSL uniform-block members using checked std140 layout arithmetic.
 */

#pragma once

#include <Core/CoreDefinitions.hpp>

#include <Templates/Expected.hpp>
#include <Templates/Optional.hpp>

#include <ShaderCompiler/ShaderCompilerTypes.hpp>

namespace Lumen
{

/**
 * @brief Reflects one uniform block and returns the offset of its closing brace.
 * @details When the block carries the inline-constants name, its instance (the identifier
 *          after the closing brace, possibly empty) and layout binding are recorded in the
 *          resource table next to the inline byte size.
 */
[[nodiscard]] TExpected<USize, FShaderCompileError> ReflectShaderUniformBlock ( FStringView InSource,
                                                                                USize InBrace,
                                                                                FStringView InBlockName,
                                                                                TOptional<UInt32> InBinding,
                                                                                UInt32 InBufferIndex,
                                                                                FShaderParameterMap &OutParameters,
                                                                                FShaderResourceTable &OutResources ) noexcept;

} // namespace Lumen
