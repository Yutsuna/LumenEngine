/**
 * @file ShaderRasterValidation.cpp
 * @brief Implements raster program validation against reflected stage resources.
 */

#include <ShaderCompiler/ShaderProgramLoader.hpp>
#include <ShaderCompiler/ShaderStageContract.hpp>

#include <Meta/Reflection.hpp>
#include <format>

/**
 * Private
 */

namespace
{

/** @brief Checks what each stage of a raster program must honour on its own. */
[[nodiscard]] Lumen::FShaderCompileStatus ValidateStage ( const Lumen::FShaderProgramSubject &InSubject,
                                                          const Lumen::FStringView InStageLabel,
                                                          const Lumen::FRasterProgramDesc &InDesc,
                                                          const Lumen::FRenderRasterProgramContract &InContract,
                                                          const Lumen::FShaderCompileOutput &InOutput ) noexcept
{
    const Lumen::FShaderResourceTable &Table = InOutput.ResourceTable;
    LUMEN_TRY( Lumen::ValidateStageEntryPoint( InSubject, InStageLabel, InOutput, InDesc.EntryPoint ) );
    LUMEN_TRY( Lumen::ValidateStageSlots( InSubject, InStageLabel, "sampler", Table.Bindings, InContract.SampledTextureCount ) );
    LUMEN_TRY( Lumen::ValidateStageSlots( InSubject, InStageLabel, "storage image", Table.StorageImages, 0U ) );
    LUMEN_TRY( Lumen::ValidateStageSlots( InSubject, InStageLabel, "storage buffer", Table.StorageBuffers, 0U ) );

    /**
     * INFO: A stage that reads nothing of the frame declares no block.
     */
    if ( Table.InlineBlockName.empty() )
    {
        return {};
    }

    LUMEN_TRY( Lumen::ValidateStageInlineBlock( InSubject, InStageLabel, InOutput,
                                                Lumen::MakeInlineBlockContract( InDesc, InContract.InlineConstantBytes ) ) );
    if ( Table.InlineConstantBytes != InContract.InlineConstantBytes ) [[unlikely]]
    {
        return Lumen::MakeUnexpected( Lumen::MakeProgramError(
            InSubject, std::format( "{} uniform block size ({} bytes) is larger than the {} bytes the renderer writes.",
                                    InStageLabel, Table.InlineConstantBytes, InContract.InlineConstantBytes ) ) );
    }
    return {};
}

} // namespace

/**
 * Public
 */

Lumen::FShaderCompileStatus Lumen::ValidateRasterShaderProgram ( const FRasterProgramDesc &InDesc,
                                                                 const ERenderRasterProgram InProgram,
                                                                 const FRasterProgramStages &InStages ) noexcept
{
    const FShaderProgramSubject Subject{ .Kind = "Raster shader program", .Name = Meta::EnumName( InProgram ) };
    if ( not InStages.Vertex or not InStages.Pixel ) [[unlikely]]
    {
        return MakeUnexpected( MakeProgramError(
            Subject, std::format( "no {} stage declares this program.", InStages.Vertex ? "pixel" : "vertex" ) ) );
    }

    const FRenderRasterProgramContract &Contract = FRenderRasterShaderSet::ProgramContracts[static_cast<USize>( InProgram )];
    LUMEN_TRY( ValidateStage( Subject, "vertex stage", InDesc, Contract, *InStages.Vertex ) );
    LUMEN_TRY( ValidateStage( Subject, "pixel stage", InDesc, Contract, *InStages.Pixel ) );

    if ( Contract.InlineConstantBytes > 0U and InStages.Vertex->ResourceTable.InlineBlockName.empty() and
         InStages.Pixel->ResourceTable.InlineBlockName.empty() ) [[unlikely]]
    {
        return MakeUnexpected(
            MakeProgramError( Subject, std::format( "no stage declares the `{}` uniform block.", InDesc.InlineBlockName ) ) );
    }
    if ( InStages.Vertex->Inputs.size() > static_cast<USize>( Contract.VertexAttributeCount ) ) [[unlikely]]
    {
        return MakeUnexpected( MakeProgramError(
            Subject, std::format( "vertex stage declares more than the {} vertex attributes of the program contract.",
                                  Contract.VertexAttributeCount ) ) );
    }
    return {};
}
