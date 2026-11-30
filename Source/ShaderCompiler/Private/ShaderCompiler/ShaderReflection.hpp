/**
 * @file ShaderReflection.hpp
 * @brief GLSL binding and std140 uniform-block reflection.
 */

#pragma once

#include <ShaderCompiler/ShaderCompilerTypes.hpp>

namespace Lumen
{

/**
 * @class FShaderReflectionParser
 * @brief GLSL binding and std140 uniform-block reflection parser.
 */
class FShaderReflectionParser final
{
public:

    [[nodiscard]] static FShaderCompileStatus Parse ( FStringView InSource,
                                                      const FShaderPreprocessOutput &InPreprocessed,
                                                      ERenderShaderStage InStage,
                                                      EShaderCompileFlags InFlags,
                                                      FShaderParameterMap &OutParameters,
                                                      FShaderResourceTable &OutResources,
                                                      TVector<FShaderDiagnostic> &OutDiagnostics ) noexcept;
};

} // namespace Lumen
