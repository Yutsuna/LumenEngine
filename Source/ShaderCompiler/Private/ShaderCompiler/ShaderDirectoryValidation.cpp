/**
 * @file ShaderDirectoryValidation.cpp
 * @brief Implements directory program validation against reflected stage resources.
 */

#include <ShaderCompiler/ShaderInlineBlockContract.hpp>
#include <ShaderCompiler/ShaderProgramLoader.hpp>

/**
 * Private
 */

namespace
{

[[nodiscard]] Lumen::FShaderCompileError MakeDirectoryProgramError ( const Lumen::FStringView InProgramName,
                                                                     const Lumen::FStringView InMessage ) noexcept
{
    Lumen::FString Message = "Shader program '";
    Message += InProgramName;
    Message += "': ";
    Message += InMessage;
    return Lumen::MakeShaderError( Lumen::EShaderIssueCode::InvalidInput, Message );
}

/* */

[[nodiscard]] Lumen::FShaderCompileStatus ValidateStage ( const Lumen::FDirectoryProgramDesc &InDesc,
                                                          const Lumen::FStringView InStageLabel,
                                                          const Lumen::FShaderCompileOutput &InOutput ) noexcept
{
    if ( InOutput.EntryPoint != InDesc.EntryPoint or not InOutput.bHasEntryPoint ) [[unlikely]]
    {
        Lumen::FString Message( InStageLabel );
        Message += " must declare the configured entry point.";
        return Lumen::MakeUnexpected( MakeDirectoryProgramError( InDesc.Name, Message ) );
    }
    if ( InDesc.InlineBlockName.empty() )
    {
        return {};
    }

    const Lumen::FInlineBlockContract Contract{ .Name     = InDesc.InlineBlockName,
                                                .Instance = InDesc.InlineBlockInstance,
                                                .Binding  = InDesc.InlineBlockBinding,
                                                .MinBytes = static_cast<Lumen::UInt32>( InDesc.InlineBlockSize ) };
    const Lumen::TOptional<Lumen::FString> Violation = Lumen::DescribeInlineBlockViolation( InStageLabel, InOutput, Contract );
    if ( Violation ) [[unlikely]]
    {
        return Lumen::MakeUnexpected( MakeDirectoryProgramError( InDesc.Name, *Violation ) );
    }
    return {};
}

} // namespace

/**
 * Public
 */

Lumen::FShaderCompileStatus Lumen::ValidateDirectoryShaderProgram ( const FDirectoryProgramDesc &InDesc,
                                                                    const FShaderCompileOutput &InVertex,
                                                                    const FShaderCompileOutput &InPixel ) noexcept
{
    LUMEN_TRY( ValidateStage( InDesc, "vertex stage", InVertex ) );
    LUMEN_TRY( ValidateStage( InDesc, "pixel stage", InPixel ) );

    if ( not InDesc.InlineBlockName.empty() and
         InVertex.ResourceTable.InlineConstantBytes != InPixel.ResourceTable.InlineConstantBytes ) [[unlikely]]
    {
        return MakeUnexpected(
            MakeDirectoryProgramError( InDesc.Name, "vertex and pixel inline constant blocks differ in size." ) );
    }
    return {};
}
