/**
 * @file ShaderPathTracingValidation.cpp
 * @brief Implements path tracing shader interface validation against reflected resources.
 */

#include <ShaderCompiler/ShaderProgramLoader.hpp>

#include <String/StringUtils.hpp>

/**
 * Private
 */

namespace
{

[[nodiscard]] inline Lumen::FShaderCompileError MakePathTracingError ( const Lumen::FStringView InProgramName,
                                                                       const Lumen::FStringView InMessage ) noexcept
{
    Lumen::FString Message = "Path tracing shader program '";
    Message += InProgramName;
    Message += "': ";
    Message += InMessage;
    return Lumen::MakeShaderError( Lumen::EShaderIssueCode::InvalidInput, Message );
}

/* */

[[nodiscard]] Lumen::FShaderCompileStatus ValidateStageFrameBlock ( const Lumen::FStringView InProgramName,
                                                                    const Lumen::FStringView InStageLabel,
                                                                    const Lumen::FPathTracingProgramDesc &InDesc,
                                                                    const Lumen::FShaderCompileOutput &InOutput ) noexcept
{
    const Lumen::FShaderResourceTable &Table = InOutput.ResourceTable;
    if ( Table.InlineBlockName != InDesc.InlineBlockName ) [[unlikely]]
    {
        Lumen::FString Message( InStageLabel );
        Message += " must declare the `";
        Message += InDesc.InlineBlockName;
        Message += "` uniform block.";
        return Lumen::MakeUnexpected( MakePathTracingError( InProgramName, Message ) );
    }
    if ( Table.InlineBlockInstance != InDesc.InlineBlockInstance ) [[unlikely]]
    {
        Lumen::FString Message( InStageLabel );
        Message += " uniform block `";
        Message += InDesc.InlineBlockName;
        Message += "` must be instanced as `";
        Message += InDesc.InlineBlockInstance;
        Message += "`.";
        return Lumen::MakeUnexpected( MakePathTracingError( InProgramName, Message ) );
    }
    if ( not Table.InlineBlockBinding or *Table.InlineBlockBinding != InDesc.InlineBlockBinding ) [[unlikely]]
    {
        Lumen::FString Message( InStageLabel );
        Message += " uniform block `";
        Message += InDesc.InlineBlockName;
        Message += "` must declare layout(binding = ";
        Message += Lumen::ToString( static_cast<Lumen::UInt64>( InDesc.InlineBlockBinding ) );
        Message += ").";
        return Lumen::MakeUnexpected( MakePathTracingError( InProgramName, Message ) );
    }
    if ( Table.InlineConstantBytes < InDesc.MinInlineConstantBytes ) [[unlikely]]
    {
        Lumen::FString Message( InStageLabel );
        Message += " uniform block size (";
        Message += Lumen::ToString( static_cast<Lumen::UInt64>( Table.InlineConstantBytes ) );
        Message += " bytes) is smaller than the expected ";
        Message += Lumen::ToString( static_cast<Lumen::UInt64>( InDesc.MinInlineConstantBytes ) );
        Message += " bytes.";
        return Lumen::MakeUnexpected( MakePathTracingError( InProgramName, Message ) );
    }
    return {};
}

/* */

/** @brief Checks that one stage declares exactly InExpectedCount samplers, on distinct texture units. */
[[nodiscard]] Lumen::FShaderCompileStatus ValidateStageSamplers ( const Lumen::FStringView InProgramName,
                                                                  const Lumen::FStringView InStageLabel,
                                                                  const Lumen::FShaderCompileOutput &InOutput,
                                                                  const Lumen::UInt32 InExpectedCount ) noexcept
{
    const Lumen::TVector<Lumen::FShaderResourceBinding> &Bindings = InOutput.ResourceTable.Bindings;
    if ( Bindings.size() != static_cast<Lumen::USize>( InExpectedCount ) ) [[unlikely]]
    {
        Lumen::FString Message( InStageLabel );
        Message += " must declare ";
        Message += Lumen::ToString( static_cast<Lumen::UInt64>( InExpectedCount ) );
        Message += " samplers; reflected ";
        Message += Lumen::ToString( static_cast<Lumen::UInt64>( Bindings.size() ) );
        Message += '.';
        return Lumen::MakeUnexpected( MakePathTracingError( InProgramName, Message ) );
    }
    for ( Lumen::USize Index = 0ULL; Index < Bindings.size(); ++Index )
    {
        for ( Lumen::USize Other = Index + 1ULL; Other < Bindings.size(); ++Other )
        {
            if ( Bindings[Index].Slot == Bindings[Other].Slot ) [[unlikely]]
            {
                Lumen::FString Message( InStageLabel );
                Message += " samplers declare duplicate texture units.";
                return Lumen::MakeUnexpected( MakePathTracingError( InProgramName, Message ) );
            }
        }
    }
    return {};
}

} // namespace

/**
 * Public
 */

Lumen::FShaderCompileStatus Lumen::ValidatePathTracingShaderProgram ( const FStringView InProgramName,
                                                                      const FPathTracingProgramDesc &InDesc,
                                                                      const FShaderCompileOutput &InVertex,
                                                                      const FShaderCompileOutput &InAccumulatePixel,
                                                                      const FShaderCompileOutput &InResolvePixel ) noexcept
{
    if ( InVertex.EntryPoint != InDesc.EntryPoint or not InVertex.bHasEntryPoint ) [[unlikely]]
    {
        return MakeUnexpected( MakePathTracingError( InProgramName, "vertex stage must declare the configured entry point." ) );
    }
    if ( InAccumulatePixel.EntryPoint != InDesc.EntryPoint or not InAccumulatePixel.bHasEntryPoint ) [[unlikely]]
    {
        return MakeUnexpected(
            MakePathTracingError( InProgramName, "accumulation pixel stage must declare the configured entry point." ) );
    }
    if ( InResolvePixel.EntryPoint != InDesc.EntryPoint or not InResolvePixel.bHasEntryPoint ) [[unlikely]]
    {
        return MakeUnexpected(
            MakePathTracingError( InProgramName, "resolve pixel stage must declare the configured entry point." ) );
    }

    if ( InVertex.Format != InAccumulatePixel.Format or InVertex.Format != InResolvePixel.Format ) [[unlikely]]
    {
        return MakeUnexpected(
            MakePathTracingError( InProgramName, "path tracing shader stages compiled to incompatible formats." ) );
    }
    if ( not InVertex.Inputs.empty() ) [[unlikely]]
    {
        return MakeUnexpected(
            MakePathTracingError( InProgramName, "fullscreen vertex stage must declare no located vertex attributes." ) );
    }

    LUMEN_TRY( ValidateStageFrameBlock( InProgramName, "accumulation pixel stage", InDesc, InAccumulatePixel ) );
    LUMEN_TRY( ValidateStageFrameBlock( InProgramName, "resolve pixel stage", InDesc, InResolvePixel ) );

    if ( InAccumulatePixel.ResourceTable.InlineConstantBytes != InResolvePixel.ResourceTable.InlineConstantBytes ) [[unlikely]]
    {
        return MakeUnexpected(
            MakePathTracingError( InProgramName, "accumulation and resolve frame uniform blocks differ in size." ) );
    }

    const TVector<FShaderStorageBufferBinding> &StorageBuffers = InAccumulatePixel.ResourceTable.StorageBuffers;
    if ( StorageBuffers.size() != static_cast<USize>( InDesc.ExpectedSceneBufferCount ) ) [[unlikely]]
    {
        FString Message = "accumulation pixel stage must declare ";
        Message += ToString( static_cast<UInt64>( InDesc.ExpectedSceneBufferCount ) );
        Message += " scene storage buffers; reflected ";
        Message += ToString( static_cast<UInt64>( StorageBuffers.size() ) );
        Message += '.';
        return MakeUnexpected( MakePathTracingError( InProgramName, Message ) );
    }

    for ( USize Index = 0ULL; Index < StorageBuffers.size(); ++Index )
    {
        for ( USize Other = Index + 1ULL; Other < StorageBuffers.size(); ++Other )
        {
            if ( StorageBuffers[Index].Slot == StorageBuffers[Other].Slot ) [[unlikely]]
            {
                return MakeUnexpected(
                    MakePathTracingError( InProgramName, "accumulation storage buffers declare duplicate binding slots." ) );
            }
        }
    }

    if ( not InResolvePixel.ResourceTable.StorageBuffers.empty() ) [[unlikely]]
    {
        return MakeUnexpected(
            MakePathTracingError( InProgramName, "resolve pixel stage must not declare scene storage buffers." ) );
    }
    LUMEN_TRY( ValidateStageSamplers( InProgramName, "accumulation pixel stage", InAccumulatePixel,
                                      FRenderPathTracingShaderSet::AccumulateTextureCount ) );
    LUMEN_TRY( ValidateStageSamplers( InProgramName, "resolve pixel stage", InResolvePixel,
                                      FRenderPathTracingShaderSet::ResolveTextureCount ) );
    return {};
}
