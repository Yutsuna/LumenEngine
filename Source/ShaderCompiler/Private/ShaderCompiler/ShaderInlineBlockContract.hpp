/**
 * @file ShaderInlineBlockContract.hpp
 * @brief Shared check of a stage's reflected inline-constants block against a declared contract.
 */

#pragma once

#include <ShaderCompiler/ShaderCompilerTypes.hpp>

#include <String/String.hpp>
#include <String/StringView.hpp>

#include <Templates/Optional.hpp>

namespace Lumen
{

/**
 * @struct FInlineBlockContract
 * @brief Identity and minimum size a stage's inline-constants block must honour.
 * @details An empty Instance accepts any instance identifier.
 */
struct FInlineBlockContract final
{
    FStringView Name;
    FStringView Instance;
    UInt32 Binding  = 0U;
    UInt32 MinBytes = 0U;
};

/**
 * @brief Describes the first way InOutput's inline block breaks InContract.
 * @param InStageLabel Subject of the sentence (for example "resolve pixel stage").
 * @return The violation sentence, or empty when the block honours the contract.
 */
[[nodiscard]] TOptional<FString> DescribeInlineBlockViolation ( FStringView InStageLabel,
                                                                const FShaderCompileOutput &InOutput,
                                                                const FInlineBlockContract &InContract ) noexcept;

} // namespace Lumen
