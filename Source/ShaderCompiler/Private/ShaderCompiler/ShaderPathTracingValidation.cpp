/**
 * @file ShaderPathTracingValidation.cpp
 * @brief Implements path tracing shader interface validation against reflected resources.
 */

#include <ShaderCompiler/ShaderProgramLoader.hpp>
#include <ShaderCompiler/ShaderStageContract.hpp>

#include <Algo/Any.hpp>
#include <String/StringUtils.hpp>

/**
 * Private
 */

namespace
{

[[nodiscard]] Lumen::FShaderProgramSubject Subject ( const Lumen::FStringView InProgramName ) noexcept
{
    return { .Kind = "Path tracing shader program", .Name = InProgramName };
}

/* */

Lumen::FShaderCompileStatus ValidateStageFrameBlock ( const Lumen::FStringView InProgramName,
                                                      const Lumen::FStringView InStageLabel,
                                                      const Lumen::FPathTracingProgramDesc &InDesc,
                                                      const Lumen::FShaderCompileOutput &InOutput ) noexcept
{
    const Lumen::FInlineBlockContract Contract{ .Name     = InDesc.InlineBlockName,
                                                .Instance = InDesc.InlineBlockInstance,
                                                .Binding  = InDesc.InlineBlockBinding,
                                                .MinBytes = InDesc.MinInlineConstantBytes };
    const Lumen::TOptional<Lumen::FString> Violation = Lumen::DescribeInlineBlockViolation( InStageLabel, InOutput, Contract );
    if ( Violation ) [[unlikely]]
    {
        return Lumen::MakeUnexpected( MakeProgramError( Subject( InProgramName ), *Violation ) );
    }
    return {};
}

/* */

/** @brief Checks what every stage shares: entry point, format and texture and image units. */
Lumen::FShaderCompileStatus ValidateStage ( const Lumen::FStringView InProgramName,
                                            const Lumen::FStringView InStageLabel,
                                            const Lumen::FPathTracingProgramDesc &InDesc,
                                            const Lumen::ERenderShaderFormat InFormat,
                                            const Lumen::FShaderCompileOutput &InOutput ) noexcept
{
    LUMEN_TRY( Lumen::ValidateStageEntryPoint( Subject( InProgramName ), InStageLabel, InOutput, InDesc.EntryPoint ) );
    if ( InOutput.Format != InFormat ) [[unlikely]]
    {
        return Lumen::MakeUnexpected(
            MakeProgramError( Subject( InProgramName ), "path tracing shader stages compiled to incompatible formats." ) );
    }
    LUMEN_TRY( Lumen::ValidateStageSlots( Subject( InProgramName ), InStageLabel, "sampler", InOutput.ResourceTable.Bindings,
                                          Lumen::FRenderPathTracingShaderSet::SampledTextureCount ) );
    return Lumen::ValidateStageSlots( Subject( InProgramName ), InStageLabel, "storage image",
                                      InOutput.ResourceTable.StorageImages,
                                      Lumen::FRenderPathTracingShaderSet::StorageImageCount );
}

/* */

/** @brief Checks that a stage declares the scene storage buffers, all of them, or none when it must not read the scene. */
Lumen::FShaderCompileStatus ValidateStageSceneBuffers ( const Lumen::FStringView InProgramName,
                                                        const Lumen::FStringView InStageLabel,
                                                        const Lumen::FShaderCompileOutput &InOutput,
                                                        const Lumen::UInt32 InExpectedCount ) noexcept
{
    const Lumen::TVector<Lumen::FShaderStorageBufferBinding> &Buffers = InOutput.ResourceTable.StorageBuffers;
    if ( Buffers.size() != static_cast<Lumen::USize>( InExpectedCount ) ) [[unlikely]]
    {
        Lumen::FString Message( InStageLabel );
        Message += " must declare ";
        Message += Lumen::ToString( static_cast<Lumen::UInt64>( InExpectedCount ) );
        Message += " scene storage buffers; reflected ";
        Message += Lumen::ToString( static_cast<Lumen::UInt64>( Buffers.size() ) );
        Message += '.';
        return Lumen::MakeUnexpected( MakeProgramError( Subject( InProgramName ), Message ) );
    }

    /**
     * INFO: The scene set is bound once for every kernel, by rank: the slots must be the first ones, without a hole.
     */

    return Lumen::ValidateStageSlots( Subject( InProgramName ), InStageLabel, "scene storage buffer", Buffers, InExpectedCount );
}

/* */

/** @brief Sentence subject naming one kernel in a diagnostic. */
inline Lumen::FString MakeKernelLabel ( const Lumen::FShaderCompileOutput &InKernel ) noexcept
{
    Lumen::FString Label = "compute kernel '";
    Label += InKernel.KernelName;
    Label += '\'';
    return Label;
}

} // namespace

/**
 * Public
 */

Lumen::FShaderCompileStatus Lumen::ValidatePathTracingShaderProgram ( const FStringView InProgramName,
                                                                      const FPathTracingProgramDesc &InDesc,
                                                                      const FPathTracingStages &InStages ) noexcept
{
    const Bool bMissingKernel = Algo::AnyOf( InStages.Kernels, [] ( const FShaderCompileOutputRef &InKernel ) noexcept -> Bool
    {
        return not InKernel;
    } );
    if ( not InStages.Vertex or not InStages.PresentPixel or bMissingKernel ) [[unlikely]]
    {
        return MakeUnexpected( MakeProgramError( Subject( InProgramName ), "a stage of the path tracing program is missing." ) );
    }

    const ERenderShaderFormat Format = InStages.Vertex->Format;
    LUMEN_TRY( ValidateStage( InProgramName, "vertex stage", InDesc, Format, *InStages.Vertex ) );
    LUMEN_TRY( ValidateStage( InProgramName, "present pixel stage", InDesc, Format, *InStages.PresentPixel ) );
    if ( not InStages.Vertex->Inputs.empty() ) [[unlikely]]
    {
        return MakeUnexpected(
            MakeProgramError( Subject( InProgramName ), "fullscreen vertex stage must declare no located vertex attributes." ) );
    }
    LUMEN_TRY( ValidateStageFrameBlock( InProgramName, "present pixel stage", InDesc, *InStages.PresentPixel ) );
    LUMEN_TRY( ValidateStageSceneBuffers( InProgramName, "present pixel stage", *InStages.PresentPixel, 0U ) );

    for ( USize Index = 0ULL; Index < InStages.Kernels.size(); ++Index )
    {
        const FShaderCompileOutput &Kernel = *InStages.Kernels[Index];
        const FString Label                = MakeKernelLabel( Kernel );
        const EPathTracingKernel Role      = static_cast<EPathTracingKernel>( Index );
        const Bool bReadsScene =
            Role == EPathTracingKernel::Reproject or Role == EPathTracingKernel::Trace or Role == EPathTracingKernel::Compose;

        LUMEN_TRY( ValidateStage( InProgramName, Label, InDesc, Format, Kernel ) );
        LUMEN_TRY( ValidateStageFrameBlock( InProgramName, Label, InDesc, Kernel ) );
        LUMEN_TRY(
            ValidateStageSceneBuffers( InProgramName, Label, Kernel, bReadsScene ? InDesc.ExpectedSceneBufferCount : 0U ) );
        if ( Kernel.ResourceTable.InlineConstantBytes != InStages.PresentPixel->ResourceTable.InlineConstantBytes ) [[unlikely]]
        {
            return MakeUnexpected(
                MakeProgramError( Subject( InProgramName ), "path tracing frame uniform blocks differ in size." ) );
        }
    }
    return {};
}
