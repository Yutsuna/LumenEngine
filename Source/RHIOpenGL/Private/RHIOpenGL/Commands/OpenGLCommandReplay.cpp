/**
 * @file OpenGLCommandReplay.cpp
 * @brief Routes recorded OpenGL command opcodes to their typed replay handlers.
 */

#include <RHIOpenGL/Commands/OpenGLCommandReplay.hpp>

#include <Templates/Expected.hpp>
#include <Templates/Unexpected.hpp>

/**
 * Public
 */

Lumen::RHI::FRHIExpected Lumen::RHIOpenGL::ReplayCommand ( const RHI::FRHICommandView &InView,
                                                           const RHI::FRHICommandStream &InStream,
                                                           const USize InIndex,
                                                           FReplayState &InState ) noexcept
{
    const UInt32 Opcode = InView.Opcode;
    switch ( static_cast<EOpenGLCommandOpcode>( Opcode ) )
    {
    case EOpenGLCommandOpcode::Transition:
        return ReplayPayload<FOpenGLTransitionPayload>( InStream, InIndex, Opcode, InState, ReplayCommandTransition );

    case EOpenGLCommandOpcode::CopyBuffer:
        return ReplayPayload<FOpenGLBufferCopyPayload>( InStream, InIndex, Opcode, InState, ReplayCommandCopyBuffer );

    case EOpenGLCommandOpcode::CopyTexture:
        return ReplayPayload<FOpenGLCopyTexturePayload>( InStream, InIndex, Opcode, InState, ReplayCommandCopyTexture );

    case EOpenGLCommandOpcode::CopyTextureToBuffer:
        return ReplayPayload<FOpenGLBufferTextureCopyPayload>( InStream, InIndex, Opcode, InState,
                                                               ReplayCommandCopyTextureToBuffer );

    case EOpenGLCommandOpcode::CopyBufferToTexture:
        return ReplayPayload<FOpenGLBufferTextureCopyPayload>( InStream, InIndex, Opcode, InState,
                                                               ReplayCommandCopyBufferToTexture );

    case EOpenGLCommandOpcode::BeginRendering:
        return ReplayCommandBeginRendering( InStream, InIndex, Opcode, InState );

    case EOpenGLCommandOpcode::EndRendering:
        return ReplayCommandEndRendering( InStream, InIndex, Opcode, InState );

    case EOpenGLCommandOpcode::SetPipeline:
        return ReplayPayload<FOpenGLSetPipelinePayload>( InStream, InIndex, Opcode, InState, ReplayCommandSetPipeline );

    case EOpenGLCommandOpcode::SetBindingSet:
        return ReplayPayload<FOpenGLBindingSetPayload>( InStream, InIndex, Opcode, InState, ReplayCommandSetBindingSet );

    case EOpenGLCommandOpcode::SetInlineConstants:
        return ReplayPayload<FOpenGLInlineConstantPayload>( InStream, InIndex, Opcode, InState, ReplayCommandSetInlineConstants );

    case EOpenGLCommandOpcode::SetVertexBuffer:
        return ReplayPayload<FOpenGLVertexBufferPayload>( InStream, InIndex, Opcode, InState, ReplayCommandSetVertexBuffer );

    case EOpenGLCommandOpcode::SetIndexBuffer:
        return ReplayPayload<FOpenGLIndexBufferPayload>( InStream, InIndex, Opcode, InState, ReplayCommandSetIndexBuffer );

    case EOpenGLCommandOpcode::Draw:
        return ReplayPayload<FOpenGLDrawPayload>( InStream, InIndex, Opcode, InState, ReplayCommandDraw );

    case EOpenGLCommandOpcode::DrawIndexed:
        return ReplayPayload<FOpenGLDrawIndexedPayload>( InStream, InIndex, Opcode, InState, ReplayCommandDrawIndexed );

    case EOpenGLCommandOpcode::DrawIndirect:
        return ReplayPayload<FOpenGLIndirectPayload>( InStream, InIndex, Opcode, InState, ReplayCommandDrawIndirect );

    case EOpenGLCommandOpcode::Dispatch:
        return ReplayPayload<FOpenGLDispatchPayload>( InStream, InIndex, Opcode, InState, ReplayCommandDispatch );

    case EOpenGLCommandOpcode::DispatchIndirect:
        return ReplayPayload<FOpenGLIndirectPayload>( InStream, InIndex, Opcode, InState, ReplayCommandDispatchIndirect );

    case EOpenGLCommandOpcode::SetViewport:
        return ReplayPayload<FOpenGLViewportPayload>( InStream, InIndex, Opcode, InState, ReplayCommandSetViewport );

    case EOpenGLCommandOpcode::SetScissor:
        return ReplayPayload<FOpenGLScissorPayload>( InStream, InIndex, Opcode, InState, ReplayCommandSetScissor );

    case EOpenGLCommandOpcode::SetBlendConstants:
        return ReplayPayload<FOpenGLFloat4Payload>( InStream, InIndex, Opcode, InState, ReplayCommandSetBlendConstants );

    case EOpenGLCommandOpcode::SetDepthBias:
        return ReplayPayload<FOpenGLDepthBiasPayload>( InStream, InIndex, Opcode, InState, ReplayCommandSetDepthBias );

    case EOpenGLCommandOpcode::SetStencilReference:
        return ReplayPayload<FOpenGLUIntPayload>( InStream, InIndex, Opcode, InState, ReplayCommandSetStencilReference );

    case EOpenGLCommandOpcode::BeginQuery:
        return ReplayPayload<FOpenGLQueryPayload>( InStream, InIndex, Opcode, InState, ReplayCommandBeginQuery );

    case EOpenGLCommandOpcode::EndQuery:
        return ReplayPayload<FOpenGLQueryPayload>( InStream, InIndex, Opcode, InState, ReplayCommandEndQuery );

    case EOpenGLCommandOpcode::BeginDebugRegion:
        return ReplayCommandBeginDebugRegion( InStream, InIndex, InState );

    case EOpenGLCommandOpcode::EndDebugRegion:
        return ReplayCommandEndDebugRegion( InStream, InIndex, InState );

    default:
        return MakeUnexpected(
            RHI::MakeRHIUnsupported( RHI::ERHIErrorCondition::Command, "Unsupported OpenGL command opcode." ) );
    }
}
