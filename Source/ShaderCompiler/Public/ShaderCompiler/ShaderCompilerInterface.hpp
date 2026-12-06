/**
 * @file ShaderCompilerInterface.hpp
 * @brief Replaceable services of the CPU-side shader compilation pipeline.
 */

#pragma once

#include <ShaderCompiler/ShaderCompilerTypes.hpp>
#include <ShaderCompilerExport.hpp>

namespace Lumen
{

/**
 * @class IShaderCompilerBackend
 * @brief Translates preprocessed shader text into the output representation.
 */
class SHADERCOMPILER_EXPORT IShaderCompilerBackend
{
public:

    virtual ~IShaderCompilerBackend () noexcept = default;

public:

    [[nodiscard]] virtual FStringView GetName () const noexcept                                                   = 0;
    [[nodiscard]] virtual ERenderShaderFormat GetOutputFormat () const noexcept                                   = 0;
    [[nodiscard]] virtual Bool Supports ( ERenderShaderStage InStage, EShaderLanguage InLanguage ) const noexcept = 0;

    /** @brief Translates text into an owned output; the facade wraps it once for sharing. */
    [[nodiscard]] virtual FShaderCompileOwnedResult
    Translate ( const FShaderCompileInput &InInput, const FShaderPreprocessOutput &InPreprocessed ) const noexcept = 0;
};

} // namespace Lumen
