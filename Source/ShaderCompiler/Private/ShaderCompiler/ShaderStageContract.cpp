/**
 * @file ShaderStageContract.cpp
 * @brief Implements the checks every program validator shares.
 */

#include <ShaderCompiler/ShaderStageContract.hpp>

#include <format>

/**
 * Private
 */

namespace
{

/** @brief End of a diagnostic that names what was found instead of what was expected, when something was. */
[[nodiscard]] Lumen::FString DescribeReflected ( const Lumen::FStringView InName ) noexcept
{
    return InName.empty() ? Lumen::FString( "." ) : std::format( "; reflected `{}`.", InName );
}

} // namespace

/**
 * Public
 */

Lumen::FShaderCompileError Lumen::MakeProgramError ( const FShaderProgramSubject &InProgram,
                                                     const FStringView InMessage ) noexcept
{
    return MakeShaderError( EShaderIssueCode::InvalidInput,
                            std::format( "{} '{}': {}", InProgram.Kind, InProgram.Name, InMessage ) );
}

/* */

Lumen::FShaderCompileStatus Lumen::ValidateStageEntryPoint ( const FShaderProgramSubject &InProgram,
                                                             const FStringView InStageLabel,
                                                             const FShaderCompileOutput &InOutput,
                                                             const FStringView InEntryPoint ) noexcept
{
    if ( InOutput.EntryPoint != InEntryPoint or not InOutput.bHasEntryPoint ) [[unlikely]]
    {
        return MakeUnexpected( MakeProgramError(
            InProgram, std::format( "{} must declare the configured entry point `{}`.", InStageLabel, InEntryPoint ) ) );
    }
    return {};
}

/* */

Lumen::FShaderCompileStatus Lumen::ValidateStageInlineBlock ( const FShaderProgramSubject &InProgram,
                                                              const FStringView InStageLabel,
                                                              const FShaderCompileOutput &InOutput,
                                                              const FInlineBlockContract &InContract ) noexcept
{
    const FShaderResourceTable &Table = InOutput.ResourceTable;
    FString Violation;
    if ( Table.InlineBlockName != InContract.Name )
    {
        Violation =
            std::format( "must declare the `{}` uniform block{}", InContract.Name, DescribeReflected( Table.InlineBlockName ) );
    }
    else if ( not InContract.Instance.empty() and Table.InlineBlockInstance != InContract.Instance )
    {
        Violation = std::format( "uniform block `{}` must be instanced as `{}`{}", InContract.Name, InContract.Instance,
                                 DescribeReflected( Table.InlineBlockInstance ) );
    }
    else if ( not Table.InlineBlockBinding or *Table.InlineBlockBinding != InContract.Binding )
    {
        Violation = std::format( "uniform block `{}` must declare layout(binding = {}).", InContract.Name, InContract.Binding );
    }
    else if ( Table.InlineConstantBytes < InContract.MinBytes )
    {
        Violation = std::format( "uniform block size ({} bytes) is smaller than the expected {} bytes.",
                                 Table.InlineConstantBytes, InContract.MinBytes );
    }
    if ( not Violation.empty() ) [[unlikely]]
    {
        return MakeUnexpected( MakeProgramError( InProgram, std::format( "{} {}", InStageLabel, Violation ) ) );
    }
    return {};
}
