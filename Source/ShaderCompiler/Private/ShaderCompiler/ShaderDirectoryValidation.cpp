/**
 * @file ShaderDirectoryValidation.cpp
 * @brief Implements directory program validation against reflected stage resources.
 */

#include <ShaderCompiler/ShaderProgramLoader.hpp>
#include <ShaderCompiler/ShaderStageContract.hpp>

/**
 * Private
 */

namespace
{

[[nodiscard]] Lumen::FShaderProgramSubject Subject ( const Lumen::FDirectoryProgramDesc &InDesc ) noexcept
{
    return { .Kind = "Shader program", .Name = InDesc.Name };
}

/* */

[[nodiscard]] Lumen::FShaderCompileStatus ValidateStage ( const Lumen::FDirectoryProgramDesc &InDesc,
                                                          const Lumen::FStringView InStageLabel,
                                                          const Lumen::FShaderCompileOutput &InOutput ) noexcept
{
    LUMEN_TRY( Lumen::ValidateStageEntryPoint( Subject( InDesc ), InStageLabel, InOutput, InDesc.EntryPoint ) );
    if ( InDesc.InlineBlockName.empty() )
    {
        return {};
    }
    return Lumen::ValidateStageInlineBlock(
        Subject( InDesc ), InStageLabel, InOutput,
        Lumen::MakeInlineBlockContract( InDesc, static_cast<Lumen::UInt32>( InDesc.InlineBlockSize ) ) );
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
        return MakeUnexpected( MakeProgramError( Subject( InDesc ), "vertex and pixel inline constant blocks differ in size." ) );
    }
    return {};
}
