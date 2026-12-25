/**
 * @file ShaderStageContract.hpp
 * @brief Checks of a compiled stage shared by every program validator.
 */

#pragma once

#include <ShaderCompiler/ShaderCompilerTypes.hpp>

#include <String/String.hpp>
#include <String/StringView.hpp>

namespace Lumen
{

/**
 * @struct FShaderProgramSubject
 * @brief Program a validation speaks about, as its diagnostics open: "<Kind> '<Name>': ".
 */
struct FShaderProgramSubject final
{
    FStringView Kind;
    FStringView Name;
};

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

/** @brief Builds the failure of one program: its subject, then InMessage. */
[[nodiscard]] FShaderCompileError MakeProgramError ( const FShaderProgramSubject &InProgram, FStringView InMessage ) noexcept;

/**
 * @brief Contract of the block a program description names, of InMinBytes at least.
 * @tparam TProgramDesc Description with InlineBlockName, InlineBlockInstance and InlineBlockBinding.
 */
template <typename TProgramDesc>
[[nodiscard]] FInlineBlockContract MakeInlineBlockContract ( const TProgramDesc &InDesc, UInt32 InMinBytes ) noexcept;

/**
 * @brief Checks that a stage declares the inline-constants block of InContract.
 * @param InStageLabel Subject of the diagnostic (for example "resolve pixel stage").
 */
[[nodiscard]] FShaderCompileStatus ValidateStageInlineBlock ( const FShaderProgramSubject &InProgram,
                                                              FStringView InStageLabel,
                                                              const FShaderCompileOutput &InOutput,
                                                              const FInlineBlockContract &InContract ) noexcept;

/** @brief Checks that a stage declares the entry point of its program. */
[[nodiscard]] FShaderCompileStatus ValidateStageEntryPoint ( const FShaderProgramSubject &InProgram,
                                                             FStringView InStageLabel,
                                                             const FShaderCompileOutput &InOutput,
                                                             FStringView InEntryPoint ) noexcept;

/** @brief Checks that every binding uses a distinct slot below InSlotCount. */
template <typename BindingType>
[[nodiscard]] FShaderCompileStatus ValidateStageSlots ( const FShaderProgramSubject &InProgram,
                                                        FStringView InStageLabel,
                                                        FStringView InResourceLabel,
                                                        const TVector<BindingType> &InBindings,
                                                        UInt32 InSlotCount ) noexcept;

} // namespace Lumen

#include "Inline/ShaderStageContract.inl"
