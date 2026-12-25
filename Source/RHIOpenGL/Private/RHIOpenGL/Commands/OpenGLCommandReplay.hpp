/**
 * @file OpenGLCommandReplay.hpp
 * @brief Declares replay state and per-opcode command handlers for recorded OpenGL streams.
 */

#pragma once

#include <Core/CoreTypes.hpp>

#include <Memory/SharedPtr.hpp>

#include <RHI/Commands/RHICommandStream.hpp>
#include <RHI/Queries/IRHIQueryPool.hpp>
#include <RHI/Types/RHIError.hpp>
#include <RHI/Types/RHITimeline.hpp>

#include <Templates/Array.hpp>
#include <Templates/Expected.hpp>
#include <Templates/Unexpected.hpp>
#include <Templates/Vector.hpp>

#include <RHIOpenGL/Commands/OpenGLCommandStreamOpcodes.hpp>
#include <RHIOpenGL/Commands/OpenGLFramebufferCache.hpp>
#include <RHIOpenGL/Commands/OpenGLStateCache.hpp>
#include <RHIOpenGL/Device/OpenGLDeviceContext.hpp>
#include <RHIOpenGL/Loader/GLDispatchTable.hpp>
#include <RHIOpenGL/Loader/GLSpec.hpp>

namespace Lumen
{

namespace RHIOpenGL
{

    /**
     * @struct FImageUnit
     * @brief One texture an image unit exposes to the shaders.
     */
    struct FImageUnit
    {
        GLuint Texture = 0U;
        GLenum Format  = 0U;
        Bool bLayered  = false;
    };

    /**
     * @struct FReplayState
     * @brief Replay-local state that changes only while walking one stream.
     */
    struct FReplayState
    {
        const FGLDispatchTable &Dispatch;
        FOpenGLDeviceContext &Context;
        FOpenGLStateCache &State;
        FOpenGLFramebufferCache &Framebuffers;
        const TVector<TSharedPtr<RHI::IRHIQueryPool>> &QueryPools;
        RHI::FRHITimelineValue Completion;
        GLuint VertexArray           = 0U;
        GLuint InlineConstantsBuffer = 0U;
        GLuint CurrentFramebuffer    = 0U;
        UInt32 FramebufferHeight     = 0U;
        UInt64 IndexBufferOffset     = 0ULL;
        GLenum IndexType             = GlUnsignedInt;
        GLenum Topology              = GlTriangles;
        UInt32 UniformUnitHighWater  = 0U;
        UInt32 StorageUnitHighWater  = 0U;
        UInt32 TextureUnitHighWater  = 0U;
        UInt32 DebugGroupDepth       = 0U;
        Bool bRendering              = false;

        /** Images of the bound sets, and whether they must be bound again before the next draw or dispatch. */
        TArray<FImageUnit, GOpenGLMaxDescriptorsPerSet> ImageUnits{};
        Bool bImageUnitsStale = false;
    };

    /**
     * @brief Reads one typed payload and forwards it to its opcode handler.
     * @tparam FPayload Trivially copyable command payload.
     * @tparam FHandler Callable invoked as InHandler( InPayload, InState ).
     */
    template <typename FPayload, typename FHandler>
    RHI::FRHIExpected ReplayPayload ( const RHI::FRHICommandStream &InStream,
                                      USize InIndex,
                                      UInt32 InOpcode,
                                      FReplayState &InState,
                                      FHandler InHandler ) noexcept;

    RHI::FRHIExpected ReplayCommandTransition ( const FOpenGLTransitionPayload &InPayload, FReplayState &InState ) noexcept;

    RHI::FRHIExpected ReplayCommandCopyBuffer ( const FOpenGLBufferCopyPayload &InPayload, FReplayState &InState ) noexcept;

    RHI::FRHIExpected ReplayCommandCopyTexture ( const FOpenGLCopyTexturePayload &InPayload, FReplayState &InState ) noexcept;

    RHI::FRHIExpected ReplayCommandCopyTextureToBuffer ( const FOpenGLBufferTextureCopyPayload &InPayload,
                                                         FReplayState &InState ) noexcept;

    RHI::FRHIExpected ReplayCommandCopyBufferToTexture ( const FOpenGLBufferTextureCopyPayload &InPayload,
                                                         FReplayState &InState ) noexcept;

    RHI::FRHIExpected ReplayCommandBeginRendering ( const RHI::FRHICommandStream &InStream,
                                                    USize InIndex,
                                                    UInt32 InOpcode,
                                                    FReplayState &InState ) noexcept;

    RHI::FRHIExpected ReplayCommandEndRendering ( const RHI::FRHICommandStream &InStream,
                                                  USize InIndex,
                                                  UInt32 InOpcode,
                                                  FReplayState &InState ) noexcept;

    RHI::FRHIExpected ReplayCommandSetPipeline ( const FOpenGLSetPipelinePayload &InPayload, FReplayState &InState ) noexcept;

    RHI::FRHIExpected ReplayCommandSetBindingSet ( const FOpenGLBindingSetPayload &InPayload, FReplayState &InState ) noexcept;

    RHI::FRHIExpected ReplayCommandSetInlineConstants ( const FOpenGLInlineConstantPayload &InPayload,
                                                        FReplayState &InState ) noexcept;

    RHI::FRHIExpected ReplayCommandSetVertexBuffer ( const FOpenGLVertexBufferPayload &InPayload,
                                                     FReplayState &InState ) noexcept;

    RHI::FRHIExpected ReplayCommandSetIndexBuffer ( const FOpenGLIndexBufferPayload &InPayload, FReplayState &InState ) noexcept;

    RHI::FRHIExpected ReplayCommandDraw ( const FOpenGLDrawPayload &InPayload, FReplayState &InState ) noexcept;

    RHI::FRHIExpected ReplayCommandDrawIndexed ( const FOpenGLDrawIndexedPayload &InPayload, FReplayState &InState ) noexcept;

    RHI::FRHIExpected ReplayCommandDrawIndirect ( const FOpenGLIndirectPayload &InPayload, FReplayState &InState ) noexcept;

    RHI::FRHIExpected ReplayCommandDispatch ( const FOpenGLDispatchPayload &InPayload, FReplayState &InState ) noexcept;

    RHI::FRHIExpected ReplayCommandDispatchIndirect ( const FOpenGLIndirectPayload &InPayload, FReplayState &InState ) noexcept;

    RHI::FRHIExpected ReplayCommandSetViewport ( const FOpenGLViewportPayload &InPayload, FReplayState &InState ) noexcept;

    RHI::FRHIExpected ReplayCommandSetScissor ( const FOpenGLScissorPayload &InPayload, FReplayState &InState ) noexcept;

    RHI::FRHIExpected ReplayCommandSetBlendConstants ( const FOpenGLFloat4Payload &InPayload, FReplayState &InState ) noexcept;

    RHI::FRHIExpected ReplayCommandSetDepthBias ( const FOpenGLDepthBiasPayload &InPayload, FReplayState &InState ) noexcept;

    RHI::FRHIExpected ReplayCommandSetStencilReference ( const FOpenGLUIntPayload &InPayload, FReplayState &InState ) noexcept;

    RHI::FRHIExpected ReplayCommandBeginQuery ( const FOpenGLQueryPayload &InPayload, FReplayState &InState ) noexcept;

    RHI::FRHIExpected ReplayCommandEndQuery ( const FOpenGLQueryPayload &InPayload, FReplayState &InState ) noexcept;

    RHI::FRHIExpected
    ReplayCommandBeginDebugRegion ( const RHI::FRHICommandStream &InStream, USize InIndex, FReplayState &InState ) noexcept;

    RHI::FRHIExpected
    ReplayCommandEndDebugRegion ( const RHI::FRHICommandStream &InStream, USize InIndex, FReplayState &InState ) noexcept;

    /**
     * @brief Replays one command by routing its opcode to its typed handler.
     */
    RHI::FRHIExpected ReplayCommand ( const RHI::FRHICommandView &InView,
                                      const RHI::FRHICommandStream &InStream,
                                      USize InIndex,
                                      FReplayState &InState ) noexcept;

} // namespace RHIOpenGL

} // namespace Lumen

#include "Inline/OpenGLCommandReplay.inl"
