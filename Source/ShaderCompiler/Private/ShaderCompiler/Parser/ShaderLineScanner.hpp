/**
 * @file ShaderLineScanner.hpp
 * @brief Comment-aware line scanning: original text paired with its directive view.
 */

#pragma once

#include <Core/CoreDefinitions.hpp>

#include <String/StringUtils.hpp>
#include <String/TextScanner.hpp>

#include <Templates/Optional.hpp>

#include <ShaderCompiler/Parser/ShaderParsing.hpp>

namespace Lumen
{

/**
 * @struct FShaderLine
 * @brief One physical line: original text, 1-based number, and its comment-free directive.
 */
struct FShaderLine final
{
    FStringView Text;
    UInt32 Line = 0U;
    TOptional<FShaderDirective> Directive;
};

/**
 * @class FShaderLineScanner
 * @brief Scans original and comment-stripped text in lockstep so directives inside block comments are ignored.
 */
class FShaderLineScanner final
{
public:

    explicit FShaderLineScanner ( const FStringView InSource ) noexcept;

public:

    [[nodiscard]] Bool AtEnd () const noexcept;
    [[nodiscard]] FShaderLine ReadLine () noexcept;

private:

    FString Sanitized;
    FTextScanner Lines;
    FTextScanner Directives;
};

} // namespace Lumen
