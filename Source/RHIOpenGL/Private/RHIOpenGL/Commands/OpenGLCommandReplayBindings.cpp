/**
 * @file OpenGLCommandReplayBindings.cpp
 * @brief Replays program, binding-set, constant and vertex-input commands.
 */

#include <RHIOpenGL/Commands/OpenGLCommandReplay.hpp>

#include <RHI/Pipelines/RHIRasterizerState.hpp>
#include <RHI/Types/RHIError.hpp>

#include <Templates/Unexpected.hpp>

/**
 * Private
 */

namespace
{

void TrimBufferUnits ( Lumen::RHIOpenGL::FOpenGLStateCache &InState,
                       const Lumen::RHIOpenGL::GLenum InTarget,
                       const Lumen::UInt32 InEnd,
                       Lumen::UInt32 &InOutHighWater ) noexcept
{
    for ( Lumen::UInt32 Index = InEnd; Index < InOutHighWater; ++Index )
    {
        InState.BindBufferBase( InTarget, Index, 0U );
    }
    InOutHighWater = InEnd > InOutHighWater ? InEnd : InOutHighWater;
}

/* */

void TrimTextureUnits ( Lumen::RHIOpenGL::FOpenGLStateCache &InState,
                        const Lumen::UInt32 InEnd,
                        Lumen::UInt32 &InOutHighWater ) noexcept
{
    for ( Lumen::UInt32 Index = InEnd; Index < InOutHighWater; ++Index )
    {
        InState.BindTextureUnit( Index, 0U );
        InState.BindSampler( Index, 0U );
    }
    InOutHighWater = InEnd > InOutHighWater ? InEnd : InOutHighWater;
}

/* */

void BindBufferRanges ( Lumen::RHIOpenGL::FOpenGLStateCache &InState,
                        const Lumen::RHIOpenGL::GLenum InTarget,
                        const Lumen::UInt32 InBase,
                        const Lumen::UInt32 InCount,
                        const Lumen::RHIOpenGL::GLuint *InBuffers ) noexcept
{
    for ( Lumen::UInt32 Index = 0U; Index < InCount; ++Index )
    {
        if ( InBuffers[Index] != 0U )
        {
            InState.BindBufferBase( InTarget, InBase + Index, InBuffers[Index] );
        }
    }
}

/* */

void BindTextureRanges ( Lumen::RHIOpenGL::FOpenGLStateCache &InState,
                         const Lumen::UInt32 InBase,
                         const Lumen::UInt32 InCount,
                         const Lumen::RHIOpenGL::GLuint *InTextures,
                         const Lumen::RHIOpenGL::GLuint *InSamplers ) noexcept
{
    for ( Lumen::UInt32 Index = 0U; Index < InCount; ++Index )
    {
        if ( InTextures[Index] != 0U )
        {
            InState.BindTextureUnit( InBase + Index, InTextures[Index] );
        }
        if ( InSamplers[Index] != 0U )
        {
            InState.BindSampler( InBase + Index, InSamplers[Index] );
        }
    }
}

} // namespace

/**
 * Public
 */

Lumen::RHI::FRHIExpected Lumen::RHIOpenGL::ReplayCommandSetPipeline ( const FOpenGLSetPipelinePayload &InPayload,
                                                                      FReplayState &InState ) noexcept
{
    InState.State.UseProgram( InPayload.Program );
    InState.bImageUnitsStale = true;

    /**
     * INFO: Graphics pipelines carry their authored rasterization into the replay:
     *       culling is enabled/disabled and faced per pipeline, front-face winding
     *       is explicit, and every color attachment gets its blending and write mask.
     *       The state cache makes rebinding the same state free.
     */

    if ( not InPayload.bIsCompute )
    {
        const RHI::ERHICullMode CullMode = static_cast<RHI::ERHICullMode>( InPayload.CullMode );
        switch ( CullMode )
        {
        case RHI::ERHICullMode::None:
            InState.State.SetEnabled( GlCullFace, false );
            break;
        case RHI::ERHICullMode::Front:
        case RHI::ERHICullMode::Back:
            InState.State.SetEnabled( GlCullFace, true );
            InState.State.SetCullFace( CullMode == RHI::ERHICullMode::Front ? GlFront : GlBack );
            break;
        default:
            break;
        }
        const RHI::ERHIFrontFace FrontFace = static_cast<RHI::ERHIFrontFace>( InPayload.FrontFace );
        InState.State.SetFrontFace( FrontFace == RHI::ERHIFrontFace::Clockwise ? GlCw : GlCcw );
        for ( UInt32 Index = 0U; Index < MaxOpenGLCommandColorAttachments; ++Index )
        {
            InState.State.SetBlend( Index, InPayload.Blend[Index] );
        }

        if ( InPayload.VertexArray != 0U )
        {
            InState.State.BindVertexArray( InPayload.VertexArray );
            InState.VertexArray = InPayload.VertexArray;
        }
    }
    return {};
}

/* */

Lumen::RHI::FRHIExpected Lumen::RHIOpenGL::ReplayCommandSetBindingSet ( const FOpenGLBindingSetPayload &InPayload,
                                                                        FReplayState &InState ) noexcept
{
    const UInt32 UniformEnd = InPayload.UniformBufferEnd;
    const UInt32 StorageEnd = InPayload.StorageBufferEnd;
    const UInt32 TextureEnd = InPayload.TextureEnd;
    TrimBufferUnits( InState.State, GlUniformBuffer, UniformEnd, InState.UniformUnitHighWater );
    TrimBufferUnits( InState.State, GlShaderStorageBuffer, StorageEnd, InState.StorageUnitHighWater );
    TrimTextureUnits( InState.State, TextureEnd, InState.TextureUnitHighWater );

    BindBufferRanges( InState.State, GlUniformBuffer, InPayload.UniformBufferBase, InPayload.UniformBufferCount,
                      InPayload.UniformBuffers );
    BindBufferRanges( InState.State, GlShaderStorageBuffer, InPayload.StorageBufferBase, InPayload.StorageBufferCount,
                      InPayload.ShaderStorageBuffers );
    BindTextureRanges( InState.State, InPayload.TextureBase, InPayload.TextureCount, InPayload.Textures, InPayload.Samplers );

    if ( InPayload.ImageBase + InPayload.ImageCount > InState.ImageUnits.size() )
    {
        return MakeUnexpected( RHI::MakeRHIInvalidLimit( "Bound sets use more image units than supported." ) );
    }
    for ( UInt32 Index = 0U; Index < InPayload.ImageCount; ++Index )
    {
        if ( InPayload.Images[Index] != 0U )
        {
            InState.ImageUnits[InPayload.ImageBase + Index] = FImageUnit{ .Texture  = InPayload.Images[Index],
                                                                          .Format   = InPayload.ImageFormats[Index],
                                                                          .bLayered = InPayload.ImageLayered[Index] };
            InState.bImageUnitsStale                        = true;
        }
    }
    return {};
}

/* */

Lumen::RHI::FRHIExpected Lumen::RHIOpenGL::ReplayCommandSetInlineConstants ( const FOpenGLInlineConstantPayload &InPayload,
                                                                             FReplayState &InState ) noexcept
{
    if ( InState.InlineConstantsBuffer != 0U and InPayload.Size != 0U and InState.Dispatch.NamedBufferSubData != nullptr )
    {
        InState.Dispatch.NamedBufferSubData( InState.InlineConstantsBuffer, static_cast<GLintptr>( InPayload.Offset ),
                                             static_cast<GLsizeiptr>( InPayload.Size ), InPayload.Values );
    }
    return {};
}

/* */

Lumen::RHI::FRHIExpected Lumen::RHIOpenGL::ReplayCommandSetVertexBuffer ( const FOpenGLVertexBufferPayload &InPayload,
                                                                          FReplayState &InState ) noexcept
{
    if ( InPayload.Buffer == 0U or InState.VertexArray == 0U )
    {
        return {};
    }
    InState.Dispatch.VertexArrayVertexBuffer( InState.VertexArray, InPayload.Slot, InPayload.Buffer,
                                              static_cast<GLintptr>( InPayload.Offset ),
                                              static_cast<GLsizei>( InPayload.Stride ) );
    return {};
}

/* */

Lumen::RHI::FRHIExpected Lumen::RHIOpenGL::ReplayCommandSetIndexBuffer ( const FOpenGLIndexBufferPayload &InPayload,
                                                                         FReplayState &InState ) noexcept
{
    if ( InPayload.Buffer == 0U or InState.VertexArray == 0U )
    {
        return {};
    }
    InState.Dispatch.VertexArrayElementBuffer( InState.VertexArray, InPayload.Buffer );
    InState.IndexBufferOffset = InPayload.Offset;
    InState.IndexType         = InPayload.IndexType;
    return {};
}
