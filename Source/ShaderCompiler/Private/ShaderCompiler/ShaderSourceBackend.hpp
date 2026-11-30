/**
 * @file ShaderSourceBackend.hpp
 * @brief GLSL-source backend: preprocessed text is handed to the driver unchanged.
 */

#pragma once

#include <ShaderCompiler/ShaderCompilerInterface.hpp>

namespace Lumen
{

/**
 * @class FShaderSourceBackend
 * @brief GLSL-source backend that hands preprocessed text to the driver.
 */
class FShaderSourceBackend final : public IShaderCompilerBackend
{
public:

    [[nodiscard]] FStringView GetName () const noexcept override;
    [[nodiscard]] ERenderShaderFormat GetOutputFormat () const noexcept override;
    [[nodiscard]] Bool Supports ( ERenderShaderStage InStage, EShaderLanguage InLanguage ) const noexcept override;
    [[nodiscard]] FShaderCompileOwnedResult Translate ( const FShaderCompileInput &InInput,
                                                        const FShaderPreprocessOutput &InPreprocessed ) const noexcept override;

private:

    UInt32 BackendVersion = 1U;
};

} // namespace Lumen
