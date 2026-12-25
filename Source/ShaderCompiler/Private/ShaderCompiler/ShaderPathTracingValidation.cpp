/**
 * @file ShaderPathTracingValidation.cpp
 * @brief Implements path tracing shader interface validation against reflected resources.
 */

#include <ShaderCompiler/ShaderProgramLoader.hpp>
#include <ShaderCompiler/ShaderStageContract.hpp>

#include <Algo/Any.hpp>
#include <format>

/**
 * Private
 */

namespace
{

/** @brief Checks what every stage shares: entry point, format and texture and image units. */
Lumen::FShaderCompileStatus ValidateStage ( const Lumen::FShaderProgramSubject &InSubject,
                                            const Lumen::FStringView InStageLabel,
                                            const Lumen::FPathTracingProgramDesc &InDesc,
                                            const Lumen::ERenderShaderFormat InFormat,
                                            const Lumen::FShaderCompileOutput &InOutput ) noexcept
{
    LUMEN_TRY( Lumen::ValidateStageEntryPoint( InSubject, InStageLabel, InOutput, InDesc.EntryPoint ) );
    if ( InOutput.Format != InFormat ) [[unlikely]]
    {
        return Lumen::MakeUnexpected(
            MakeProgramError( InSubject, "path tracing shader stages compiled to incompatible formats." ) );
    }
    LUMEN_TRY( Lumen::ValidateStageSlots( InSubject, InStageLabel, "sampler", InOutput.ResourceTable.Bindings,
                                          Lumen::FRenderPathTracingShaderSet::SampledTextureCount ) );
    return Lumen::ValidateStageSlots( InSubject, InStageLabel, "storage image", InOutput.ResourceTable.StorageImages,
                                      Lumen::FRenderPathTracingShaderSet::StorageImageCount );
}

/* */

/** @brief Checks that a stage declares the scene storage buffers, all of them, or none when it must not read the scene. */
Lumen::FShaderCompileStatus ValidateStageSceneBuffers ( const Lumen::FShaderProgramSubject &InSubject,
                                                        const Lumen::FStringView InStageLabel,
                                                        const Lumen::FShaderCompileOutput &InOutput,
                                                        const Lumen::UInt32 InExpectedCount ) noexcept
{
    const Lumen::TVector<Lumen::FShaderStorageBufferBinding> &Buffers = InOutput.ResourceTable.StorageBuffers;
    if ( Buffers.size() != static_cast<Lumen::USize>( InExpectedCount ) ) [[unlikely]]
    {
        return Lumen::MakeUnexpected(
            MakeProgramError( InSubject, std::format( "{} must declare {} scene storage buffers; reflected {}.", InStageLabel,
                                                      InExpectedCount, Buffers.size() ) ) );
    }

    /**
     * INFO: The scene set is bound once for every kernel, by rank: the slots must be the first ones, without a hole.
     */

    return Lumen::ValidateStageSlots( InSubject, InStageLabel, "scene storage buffer", Buffers, InExpectedCount );
}

} // namespace

/**
 * Public
 */

Lumen::FShaderCompileStatus Lumen::ValidatePathTracingShaderProgram ( const FPathTracingProgramDesc &InDesc,
                                                                      const FPathTracingStages &InStages ) noexcept
{
    const FShaderProgramSubject Subject{ .Kind = "Path tracing shader program", .Name = InDesc.Name };
    const Bool bMissingKernel = Algo::AnyOf( InStages.Kernels, [] ( const FShaderCompileOutputRef &InKernel ) noexcept -> Bool
    {
        return not InKernel;
    } );
    if ( not InStages.Vertex or not InStages.PresentPixel or bMissingKernel ) [[unlikely]]
    {
        return MakeUnexpected( MakeProgramError( Subject, "a stage of the path tracing program is missing." ) );
    }

    const ERenderShaderFormat Format = InStages.Vertex->Format;
    const FInlineBlockContract FrameBlock =
        MakeInlineBlockContract( InDesc, FRenderPathTracingShaderSet::ExpectedInlineConstantBytes );

    LUMEN_TRY( ValidateStage( Subject, "vertex stage", InDesc, Format, *InStages.Vertex ) );
    LUMEN_TRY( ValidateStage( Subject, "present pixel stage", InDesc, Format, *InStages.PresentPixel ) );
    if ( not InStages.Vertex->Inputs.empty() ) [[unlikely]]
    {
        return MakeUnexpected(
            MakeProgramError( Subject, "fullscreen vertex stage must declare no located vertex attributes." ) );
    }
    LUMEN_TRY( ValidateStageInlineBlock( Subject, "present pixel stage", *InStages.PresentPixel, FrameBlock ) );
    LUMEN_TRY( ValidateStageSceneBuffers( Subject, "present pixel stage", *InStages.PresentPixel, 0U ) );

    for ( USize Index = 0ULL; Index < InStages.Kernels.size(); ++Index )
    {
        const FShaderCompileOutput &Kernel = *InStages.Kernels[Index];
        const FString Label                = std::format( "compute kernel '{}'", Kernel.KernelName );
        const EPathTracingKernel Role      = static_cast<EPathTracingKernel>( Index );
        const Bool bReadsScene =
            Role == EPathTracingKernel::Reproject or Role == EPathTracingKernel::Trace or Role == EPathTracingKernel::Compose;

        LUMEN_TRY( ValidateStage( Subject, Label, InDesc, Format, Kernel ) );
        LUMEN_TRY( ValidateStageInlineBlock( Subject, Label, Kernel, FrameBlock ) );
        LUMEN_TRY( ValidateStageSceneBuffers( Subject, Label, Kernel,
                                              bReadsScene ? FRenderPathTracingShaderSet::ExpectedSceneBufferCount : 0U ) );
        if ( Kernel.ResourceTable.InlineConstantBytes != InStages.PresentPixel->ResourceTable.InlineConstantBytes ) [[unlikely]]
        {
            return MakeUnexpected( MakeProgramError( Subject, "path tracing frame uniform blocks differ in size." ) );
        }
    }
    return {};
}
