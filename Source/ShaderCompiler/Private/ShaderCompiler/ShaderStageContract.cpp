/**
 * @file ShaderStageContract.cpp
 * @brief Implements the checks every program validator shares.
 */

#include <ShaderCompiler/ShaderStageContract.hpp>

#include <String/StringUtils.hpp>

/**
 * Public
 */

Lumen::FShaderCompileError Lumen::MakeProgramError ( const FShaderProgramSubject &InProgram,
                                                     const FStringView InMessage ) noexcept
{
    FString Message( InProgram.Kind );
    Message += " '";
    Message += InProgram.Name;
    Message += "': ";
    Message += InMessage;
    return MakeShaderError( EShaderIssueCode::InvalidInput, Message );
}

/* */

Lumen::FShaderCompileStatus Lumen::ValidateStageEntryPoint ( const FShaderProgramSubject &InProgram,
                                                             const FStringView InStageLabel,
                                                             const FShaderCompileOutput &InOutput,
                                                             const FStringView InEntryPoint ) noexcept
{
    if ( InOutput.EntryPoint != InEntryPoint or not InOutput.bHasEntryPoint ) [[unlikely]]
    {
        FString Message( InStageLabel );
        Message += " must declare the configured entry point.";
        return MakeUnexpected( MakeProgramError( InProgram, Message ) );
    }
    return {};
}

/* */

Lumen::TOptional<Lumen::FString> Lumen::DescribeInlineBlockViolation ( const FStringView InStageLabel,
                                                                       const FShaderCompileOutput &InOutput,
                                                                       const FInlineBlockContract &InContract ) noexcept
{
    const FShaderResourceTable &Table = InOutput.ResourceTable;
    if ( Table.InlineBlockName != InContract.Name ) [[unlikely]]
    {
        FString Message( InStageLabel );
        Message += " must declare the `";
        Message += InContract.Name;
        Message += "` uniform block.";
        return TOptional<FString>( std::move( Message ) );
    }
    if ( not InContract.Instance.empty() and Table.InlineBlockInstance != InContract.Instance ) [[unlikely]]
    {
        FString Message( InStageLabel );
        Message += " uniform block `";
        Message += InContract.Name;
        Message += "` must be instanced as `";
        Message += InContract.Instance;
        Message += "`.";
        return TOptional<FString>( std::move( Message ) );
    }
    if ( not Table.InlineBlockBinding or *Table.InlineBlockBinding != InContract.Binding ) [[unlikely]]
    {
        FString Message( InStageLabel );
        Message += " uniform block `";
        Message += InContract.Name;
        Message += "` must declare layout(binding = ";
        Message += ToString( static_cast<UInt64>( InContract.Binding ) );
        Message += ").";
        return TOptional<FString>( std::move( Message ) );
    }
    if ( Table.InlineConstantBytes < InContract.MinBytes ) [[unlikely]]
    {
        FString Message( InStageLabel );
        Message += " uniform block size (";
        Message += ToString( static_cast<UInt64>( Table.InlineConstantBytes ) );
        Message += " bytes) is smaller than the expected ";
        Message += ToString( static_cast<UInt64>( InContract.MinBytes ) );
        Message += " bytes.";
        return TOptional<FString>( std::move( Message ) );
    }
    return {};
}
