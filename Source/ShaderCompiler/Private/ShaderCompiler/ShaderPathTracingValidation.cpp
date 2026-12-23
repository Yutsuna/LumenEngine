/**
 * @file ShaderPathTracingValidation.cpp
 * @brief Implements path tracing shader interface validation against reflected resources.
 */

#include <ShaderCompiler/ShaderInlineBlockContract.hpp>
#include <ShaderCompiler/ShaderProgramLoader.hpp>

#include <Algo/Any.hpp>
#include <String/StringUtils.hpp>

/**
 * Private
 */

namespace
{

inline Lumen::FShaderCompileError MakePathTracingError ( const Lumen::FStringView InProgramName,
                                                                       const Lumen::FStringView InMessage ) noexcept
{
    Lumen::FString Message = "Path tracing shader program '";
    Message += InProgramName;
    Message += "': ";
    Message += InMessage;
    return Lumen::MakeShaderError( Lumen::EShaderIssueCode::InvalidInput, Message );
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
        return Lumen::MakeUnexpected( MakePathTracingError( InProgramName, *Violation ) );
    }
    return {};
}

/* */

/** @brief Checks that every binding uses a distinct slot below InSlotCount. */
template <typename BindingType>
Lumen::FShaderCompileStatus ValidateStageSlots ( const Lumen::FStringView InProgramName,
                                                               const Lumen::FStringView InStageLabel,
                                                               const Lumen::FStringView InResourceLabel,
                                                               const Lumen::TVector<BindingType> &InBindings,
                                                               const Lumen::UInt32 InSlotCount ) noexcept
{
    for ( Lumen::USize Index = 0ULL; Index < InBindings.size(); ++Index )
    {
        Lumen::FStringView Violation;
        if ( InBindings[Index].Slot >= InSlotCount )
        {
            Violation = " outside the units of the path tracing contract.";
        }
        for ( Lumen::USize Other = Index + 1ULL; Other < InBindings.size(); ++Other )
        {
            if ( InBindings[Index].Slot == InBindings[Other].Slot )
            {
                Violation = " on a slot another one already uses.";
            }
        }
        if ( not Violation.empty() ) [[unlikely]]
        {
            Lumen::FString Message( InStageLabel );
            Message += " declares the ";
            Message += InResourceLabel;
            Message += " '";
            Message += InBindings[Index].Name;
            Message += '\'';
            Message += Violation;
            return Lumen::MakeUnexpected( MakePathTracingError( InProgramName, Message ) );
        }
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
    if ( InOutput.EntryPoint != InDesc.EntryPoint or not InOutput.bHasEntryPoint ) [[unlikely]]
    {
        Lumen::FString Message( InStageLabel );
        Message += " must declare the configured entry point.";
        return Lumen::MakeUnexpected( MakePathTracingError( InProgramName, Message ) );
    }
    if ( InOutput.Format != InFormat ) [[unlikely]]
    {
        return Lumen::MakeUnexpected(
            MakePathTracingError( InProgramName, "path tracing shader stages compiled to incompatible formats." ) );
    }
    LUMEN_TRY( ValidateStageSlots( InProgramName, InStageLabel, "sampler", InOutput.ResourceTable.Bindings,
                                   Lumen::FRenderPathTracingShaderSet::SampledTextureCount ) );
    return ValidateStageSlots( InProgramName, InStageLabel, "storage image", InOutput.ResourceTable.StorageImages,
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
        return Lumen::MakeUnexpected( MakePathTracingError( InProgramName, Message ) );
    }

    /**
     * INFO: The scene set is bound once for every kernel, by rank: the slots must be the first ones, without a hole.
     */

    return ValidateStageSlots( InProgramName, InStageLabel, "scene storage buffer", Buffers, InExpectedCount );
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
        return MakeUnexpected( MakePathTracingError( InProgramName, "a stage of the path tracing program is missing." ) );
    }

    const ERenderShaderFormat Format = InStages.Vertex->Format;
    LUMEN_TRY( ValidateStage( InProgramName, "vertex stage", InDesc, Format, *InStages.Vertex ) );
    LUMEN_TRY( ValidateStage( InProgramName, "present pixel stage", InDesc, Format, *InStages.PresentPixel ) );
    if ( not InStages.Vertex->Inputs.empty() ) [[unlikely]]
    {
        return MakeUnexpected(
            MakePathTracingError( InProgramName, "fullscreen vertex stage must declare no located vertex attributes." ) );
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
            return MakeUnexpected( MakePathTracingError( InProgramName, "path tracing frame uniform blocks differ in size." ) );
        }
    }
    return {};
}
