/**
 * @file ShaderRasterValidation.cpp
 * @brief Implements raster program validation against reflected stage resources.
 */

#include <ShaderCompiler/ShaderProgramLoader.hpp>
#include <ShaderCompiler/ShaderStageContract.hpp>

#include <Meta/Reflection.hpp>
#include <String/StringUtils.hpp>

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

    const Lumen::FInlineBlockContract Block{ .Name     = InDesc.InlineBlockName,
                                             .Instance = InDesc.InlineBlockInstance,
                                             .Binding  = InDesc.InlineBlockBinding,
                                             .MinBytes = InContract.InlineConstantBytes };
    const Lumen::TOptional<Lumen::FString> Violation = Lumen::DescribeInlineBlockViolation( InStageLabel, InOutput, Block );
    if ( Violation ) [[unlikely]]
    {
        return Lumen::MakeUnexpected( Lumen::MakeProgramError( InSubject, *Violation ) );
    }
    if ( Table.InlineConstantBytes != InContract.InlineConstantBytes ) [[unlikely]]
    {
        Lumen::FString Message( InStageLabel );
        Message += " uniform block size (";
        Message += Lumen::ToString( static_cast<Lumen::UInt64>( Table.InlineConstantBytes ) );
        Message += " bytes) is larger than the ";
        Message += Lumen::ToString( static_cast<Lumen::UInt64>( InContract.InlineConstantBytes ) );
        Message += " bytes the renderer writes.";
        return Lumen::MakeUnexpected( Lumen::MakeProgramError( InSubject, Message ) );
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
        FString Message = "no ";
        Message += InStages.Vertex ? "pixel" : "vertex";
        Message += " stage declares this program.";
        return MakeUnexpected( MakeProgramError( Subject, Message ) );
    }

    const FRenderRasterProgramContract &Contract = FRenderRasterShaderSet::ProgramContracts[static_cast<USize>( InProgram )];
    LUMEN_TRY( ValidateStage( Subject, "vertex stage", InDesc, Contract, *InStages.Vertex ) );
    LUMEN_TRY( ValidateStage( Subject, "pixel stage", InDesc, Contract, *InStages.Pixel ) );

    if ( Contract.InlineConstantBytes > 0U and InStages.Vertex->ResourceTable.InlineBlockName.empty() and
         InStages.Pixel->ResourceTable.InlineBlockName.empty() ) [[unlikely]]
    {
        FString Message = "no stage declares the `";
        Message += InDesc.InlineBlockName;
        Message += "` uniform block.";
        return MakeUnexpected( MakeProgramError( Subject, Message ) );
    }
    if ( InStages.Vertex->Inputs.size() > static_cast<USize>( Contract.VertexAttributeCount ) ) [[unlikely]]
    {
        FString Message = "vertex stage declares more than the ";
        Message += ToString( static_cast<UInt64>( Contract.VertexAttributeCount ) );
        Message += " vertex attributes of the program contract.";
        return MakeUnexpected( MakeProgramError( Subject, Message ) );
    }
    return {};
}
