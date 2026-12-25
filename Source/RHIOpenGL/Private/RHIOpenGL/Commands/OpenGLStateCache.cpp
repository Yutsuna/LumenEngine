/**
 * @file OpenGLStateCache.cpp
 * @brief Implements redundant-state elimination over the GL dispatch table.
 */

#include <RHIOpenGL/Commands/OpenGLStateCache.hpp>

#include <Algo/Find.hpp>

#include <RHIOpenGL/Types/OpenGLStateMapping.hpp>

/**
 * Private
 */

namespace
{

/** No GL object has this name, and zero would mean that nothing is bound. */
constexpr Lumen::RHIOpenGL::GLuint UnknownObject = ~0U;

/** Every stencil format has eight bits: they are all compared and all written. */
constexpr Lumen::UInt32 StencilValueMask = 0xFFU;

/** @return The GL blend factor of a portable one. */
constexpr Lumen::RHIOpenGL::GLenum ToGLBlendFactor ( const Lumen::RHI::ERHIBlendFactor InFactor ) noexcept
{
    switch ( InFactor )
    {
    case Lumen::RHI::ERHIBlendFactor::Zero:
        return Lumen::RHIOpenGL::GlZero;
    case Lumen::RHI::ERHIBlendFactor::One:
        return Lumen::RHIOpenGL::GlOne;
    case Lumen::RHI::ERHIBlendFactor::SourceAlpha:
        return Lumen::RHIOpenGL::GlSrcAlpha;
    case Lumen::RHI::ERHIBlendFactor::InverseSourceAlpha:
        return Lumen::RHIOpenGL::GlOneMinusSrcAlpha;
    case Lumen::RHI::ERHIBlendFactor::DestinationColor:
        return Lumen::RHIOpenGL::GlDstColor;
    case Lumen::RHI::ERHIBlendFactor::InverseDestinationColor:
        return Lumen::RHIOpenGL::GlOneMinusDstColor;
    }
    return Lumen::RHIOpenGL::GlOne;
}

/* */

/** @return The GL blend equation of a portable operation. */
constexpr Lumen::RHIOpenGL::GLenum ToGLBlendEquation ( const Lumen::RHI::ERHIBlendOp InOp ) noexcept
{
    switch ( InOp )
    {
    case Lumen::RHI::ERHIBlendOp::Add:
        return Lumen::RHIOpenGL::GlFuncAdd;
    case Lumen::RHI::ERHIBlendOp::Subtract:
        return Lumen::RHIOpenGL::GlFuncSubtract;
    case Lumen::RHI::ERHIBlendOp::ReverseSubtract:
        return Lumen::RHIOpenGL::GlFuncRevSubtract;
    case Lumen::RHI::ERHIBlendOp::Min:
        return Lumen::RHIOpenGL::GlMin;
    case Lumen::RHI::ERHIBlendOp::Max:
        return Lumen::RHIOpenGL::GlMax;
    }
    return Lumen::RHIOpenGL::GlFuncAdd;
}

/* */

/** @return The GL polygon mode of a portable fill mode. */
constexpr Lumen::RHIOpenGL::GLenum ToGLPolygonMode ( const Lumen::RHI::ERHIFillMode InFill ) noexcept
{
    switch ( InFill )
    {
    case Lumen::RHI::ERHIFillMode::Solid:
        return Lumen::RHIOpenGL::GlFill;
    case Lumen::RHI::ERHIFillMode::Wireframe:
        return Lumen::RHIOpenGL::GlLine;
    case Lumen::RHI::ERHIFillMode::Point:
        return Lumen::RHIOpenGL::GlPoint;
    }
    return Lumen::RHIOpenGL::GlFill;
}

/* */

/** @return The GL stencil operation of a portable one. */
constexpr Lumen::RHIOpenGL::GLenum ToGLStencilOp ( const Lumen::RHI::ERHIStencilOp InOp ) noexcept
{
    switch ( InOp )
    {
    case Lumen::RHI::ERHIStencilOp::Keep:
        return Lumen::RHIOpenGL::GlKeep;
    case Lumen::RHI::ERHIStencilOp::Zero:
        return Lumen::RHIOpenGL::GlZero;
    case Lumen::RHI::ERHIStencilOp::Replace:
        return Lumen::RHIOpenGL::GlReplace;
    case Lumen::RHI::ERHIStencilOp::IncrementClamp:
        return Lumen::RHIOpenGL::GlIncrement;
    case Lumen::RHI::ERHIStencilOp::DecrementClamp:
        return Lumen::RHIOpenGL::GlDecrement;
    case Lumen::RHI::ERHIStencilOp::Invert:
        return Lumen::RHIOpenGL::GlInvert;
    case Lumen::RHI::ERHIStencilOp::IncrementWrap:
        return Lumen::RHIOpenGL::GlIncrementWrap;
    case Lumen::RHI::ERHIStencilOp::DecrementWrap:
        return Lumen::RHIOpenGL::GlDecrementWrap;
    }
    return Lumen::RHIOpenGL::GlKeep;
}

/* */

/** @return Whether InMask writes the channel of rank InChannel (red is zero). */
constexpr Lumen::RHIOpenGL::GLboolean WritesChannel ( const Lumen::UInt8 InMask, const Lumen::UInt32 InChannel ) noexcept
{
    return static_cast<Lumen::RHIOpenGL::GLboolean>( ( static_cast<Lumen::UInt32>( InMask ) >> InChannel ) & 1U );
}

} // namespace

/**
 * Public
 */

Lumen::RHIOpenGL::FOpenGLStateCache::FOpenGLStateCache ( const FGLDispatchTable &InDispatch ) noexcept : Dispatch( InDispatch )
{
    /* */
}

/* */

Lumen::RHIOpenGL::FOpenGLStateCache::~FOpenGLStateCache () noexcept = default;

/* */

void Lumen::RHIOpenGL::FOpenGLStateCache::ForgetBindings () noexcept
{
    CurrentProgram     = UnknownObject;
    CurrentVertexArray = UnknownObject;
    for ( TArray<GLuint, 32U> &Buffers : BoundBuffers )
    {
        Buffers.fill( UnknownObject );
    }
    BoundTextures.fill( UnknownObject );
    BoundSamplers.fill( UnknownObject );
}

/* */

void Lumen::RHIOpenGL::FOpenGLStateCache::UseProgram ( const GLuint InProgram ) noexcept
{
    if ( CurrentProgram == InProgram )
    {
        return;
    }
    if ( Dispatch.UseProgram != nullptr )
    {
        Dispatch.UseProgram( InProgram );
    }
    CurrentProgram = InProgram;
}

/* */

void Lumen::RHIOpenGL::FOpenGLStateCache::BindVertexArray ( const GLuint InVertexArray ) noexcept
{
    if ( CurrentVertexArray == InVertexArray )
    {
        return;
    }
    if ( Dispatch.BindVertexArray != nullptr )
    {
        Dispatch.BindVertexArray( InVertexArray );
    }
    CurrentVertexArray = InVertexArray;
}

/* */

void Lumen::RHIOpenGL::FOpenGLStateCache::BindBufferBase ( const GLenum InTarget,
                                                           const GLuint InIndex,
                                                           const GLuint InBuffer ) noexcept
{
    if ( const TOptional<USize> TargetIndex = GetTargetIndex( InTarget ) )
    {
        if ( InIndex >= 32U )
        {
            return;
        }
        if ( BoundBuffers[*TargetIndex][InIndex] == InBuffer )
        {
            return;
        }
        BoundBuffers[*TargetIndex][InIndex] = InBuffer;
    }
    if ( Dispatch.BindBufferBase != nullptr )
    {
        Dispatch.BindBufferBase( InTarget, InIndex, InBuffer );
    }
}

/* */

void Lumen::RHIOpenGL::FOpenGLStateCache::BindBuffer ( const GLenum InTarget, const GLuint InBuffer ) noexcept
{
    if ( const TOptional<USize> TargetIndex = GetTargetIndex( InTarget ) )
    {
        if ( BoundBuffers[*TargetIndex][0] == InBuffer )
        {
            return;
        }
        BoundBuffers[*TargetIndex][0] = InBuffer;
    }
    if ( Dispatch.BindBuffer != nullptr )
    {
        Dispatch.BindBuffer( InTarget, InBuffer );
    }
}

/* */

void Lumen::RHIOpenGL::FOpenGLStateCache::BindTextureUnit ( const GLuint InUnit, const GLuint InTexture ) noexcept
{
    if ( InUnit < 32U )
    {
        if ( BoundTextures[InUnit] == InTexture )
        {
            return;
        }
        BoundTextures[InUnit] = InTexture;
    }
    if ( Dispatch.BindTextureUnit != nullptr )
    {
        Dispatch.BindTextureUnit( InUnit, InTexture );
    }
}

/* */

void Lumen::RHIOpenGL::FOpenGLStateCache::BindSampler ( const GLuint InUnit, const GLuint InSampler ) noexcept
{
    if ( InUnit < 32U )
    {
        if ( BoundSamplers[InUnit] == InSampler )
        {
            return;
        }
        BoundSamplers[InUnit] = InSampler;
    }
    if ( Dispatch.BindSampler != nullptr )
    {
        Dispatch.BindSampler( InUnit, InSampler );
    }
}

/* */

void Lumen::RHIOpenGL::FOpenGLStateCache::SetViewport ( const Int32 InX,
                                                        const Int32 InY,
                                                        const GLsizei InWidth,
                                                        const GLsizei InHeight ) noexcept
{
    if ( CurrentViewport[0] == InX and CurrentViewport[1] == InY and CurrentViewport[2] == static_cast<Int32>( InWidth ) and
         CurrentViewport[3] == static_cast<Int32>( InHeight ) )
    {
        return;
    }
    if ( Dispatch.Viewport != nullptr )
    {
        Dispatch.Viewport( InX, InY, InWidth, InHeight );
    }
    CurrentViewport[0] = InX;
    CurrentViewport[1] = InY;
    CurrentViewport[2] = static_cast<Int32>( InWidth );
    CurrentViewport[3] = static_cast<Int32>( InHeight );
}

/* */

void Lumen::RHIOpenGL::FOpenGLStateCache::SetDepthRange ( const Float32 InMinimum, const Float32 InMaximum ) noexcept
{
    if ( CurrentDepthRange[0] == InMinimum and CurrentDepthRange[1] == InMaximum )
    {
        return;
    }
    Dispatch.DepthRangef( InMinimum, InMaximum );
    CurrentDepthRange[0] = InMinimum;
    CurrentDepthRange[1] = InMaximum;
}

/* */

void Lumen::RHIOpenGL::FOpenGLStateCache::SetScissor (
    const Bool InbEnabled, const Int32 InX, const Int32 InY, const GLsizei InWidth, const GLsizei InHeight ) noexcept
{
    SetEnabled( GlScissorTest, InbEnabled );
    if ( CurrentScissor[0] == InX and CurrentScissor[1] == InY and CurrentScissor[2] == static_cast<Int32>( InWidth ) and
         CurrentScissor[3] == static_cast<Int32>( InHeight ) )
    {
        return;
    }
    if ( Dispatch.Scissor != nullptr )
    {
        Dispatch.Scissor( InX, InY, InWidth, InHeight );
    }
    CurrentScissor[0] = InX;
    CurrentScissor[1] = InY;
    CurrentScissor[2] = static_cast<Int32>( InWidth );
    CurrentScissor[3] = static_cast<Int32>( InHeight );
}

/* */

void Lumen::RHIOpenGL::FOpenGLStateCache::Enable ( const GLenum InCapability ) noexcept
{
    SetEnabled( InCapability, true );
}

/* */

void Lumen::RHIOpenGL::FOpenGLStateCache::Disable ( const GLenum InCapability ) noexcept
{
    SetEnabled( InCapability, false );
}

/* */

void Lumen::RHIOpenGL::FOpenGLStateCache::SetEnabled ( const GLenum InCapability, const Bool InbEnabled ) noexcept
{
    if ( FCapabilityState *Capability =
             Algo::FindIf( Capabilities, [InCapability] ( const FCapabilityState &InState ) noexcept -> Bool
    {
        return InState.Capability == InCapability;
    } ) )
    {
        if ( Capability->bEnabled == InbEnabled )
        {
            return;
        }
        Capability->bEnabled = InbEnabled;
        if ( InbEnabled )
        {
            if ( Dispatch.Enable != nullptr )
            {
                Dispatch.Enable( InCapability );
            }
        }
        else if ( Dispatch.Disable != nullptr )
        {
            Dispatch.Disable( InCapability );
        }
        return;
    }

    FCapabilityState Capability;
    Capability.Capability = InCapability;
    Capability.bEnabled   = InbEnabled;
    Capabilities.push_back( Capability );
    if ( InbEnabled )
    {
        if ( Dispatch.Enable != nullptr )
        {
            Dispatch.Enable( InCapability );
        }
    }
    else if ( Dispatch.Disable != nullptr )
    {
        Dispatch.Disable( InCapability );
    }
}

/* */

void Lumen::RHIOpenGL::FOpenGLStateCache::SetRasterizer ( const RHI::FRHIRasterizerState &InRasterizer ) noexcept
{
    SetEnabled( GlCullFace, InRasterizer.Cull != RHI::ERHICullMode::None );
    if ( InRasterizer.Cull != RHI::ERHICullMode::None )
    {
        SetCullFace( InRasterizer.Cull == RHI::ERHICullMode::Front ? GlFront : GlBack );
    }
    SetFrontFace( InRasterizer.FrontFace == RHI::ERHIFrontFace::Clockwise ? GlCw : GlCcw );
    SetPolygonMode( ToGLPolygonMode( InRasterizer.Fill ) );
    SetEnabled( GlDepthClamp, not InRasterizer.bDepthClip );
    SetDepthBias( InRasterizer.DepthBiasConstant, InRasterizer.DepthBiasSlope );
}

/* */

void Lumen::RHIOpenGL::FOpenGLStateCache::SetDepthBias ( const Float32 InConstant, const Float32 InSlope ) noexcept
{
    const Bool bBiased = InConstant != 0.0F or InSlope != 0.0F;
    SetEnabled( GlPolygonOffsetFill, bBiased );
    SetEnabled( GlPolygonOffsetLine, bBiased );
    SetEnabled( GlPolygonOffsetPoint, bBiased );
    if ( not bBiased or ( CurrentDepthBias[0] == InConstant and CurrentDepthBias[1] == InSlope ) )
    {
        return;
    }
    Dispatch.PolygonOffset( InSlope, InConstant );
    CurrentDepthBias[0] = InConstant;
    CurrentDepthBias[1] = InSlope;
}

/* */

void Lumen::RHIOpenGL::FOpenGLStateCache::SetDepthStencil ( const RHI::FRHIDepthStencilState &InDepthStencil ) noexcept
{
    SetEnabled( GlDepthTest, InDepthStencil.bDepthTest );
    SetEnabled( GlStencilTest, InDepthStencil.bStencilTest );
    SetDepthWrite( InDepthStencil.bDepthWrite );
    if ( CurrentDepthStencil.DepthCompare != InDepthStencil.DepthCompare )
    {
        Dispatch.DepthFunc( MapOpenGLCompareFunction( InDepthStencil.DepthCompare ) );
        CurrentDepthStencil.DepthCompare = InDepthStencil.DepthCompare;
    }

    constexpr UInt32 InitialReference = 0U;
    SetStencilFace( GlFront, CurrentDepthStencil.Front, InDepthStencil.Front, InitialReference );
    SetStencilFace( GlBack, CurrentDepthStencil.Back, InDepthStencil.Back, InitialReference );
    CurrentStencilReference = InitialReference;
}

/* */

void Lumen::RHIOpenGL::FOpenGLStateCache::SetStencilReference ( const UInt32 InReference ) noexcept
{
    SetStencilFace( GlFront, CurrentDepthStencil.Front, CurrentDepthStencil.Front, InReference );
    SetStencilFace( GlBack, CurrentDepthStencil.Back, CurrentDepthStencil.Back, InReference );
    CurrentStencilReference = InReference;
}

/* */

void Lumen::RHIOpenGL::FOpenGLStateCache::SetDepthWrite ( const Bool InbEnabled ) noexcept
{
    if ( CurrentDepthStencil.bDepthWrite == InbEnabled )
    {
        return;
    }
    Dispatch.DepthMask( static_cast<GLboolean>( InbEnabled ) );
    CurrentDepthStencil.bDepthWrite = InbEnabled;
}

/* */

Lumen::Bool Lumen::RHIOpenGL::FOpenGLStateCache::IsDepthWritten () const noexcept
{
    return CurrentDepthStencil.bDepthWrite;
}

/* */

void Lumen::RHIOpenGL::FOpenGLStateCache::SetMultisample ( const RHI::FRHIMultisampleState &InMultisample ) noexcept
{
    constexpr UInt32 EverySample = RHI::FRHIMultisampleState{}.SampleMask;
    SetEnabled( GlSampleAlphaToCoverage, InMultisample.bAlphaToCoverage );
    SetEnabled( GlSampleMask, InMultisample.SampleMask != EverySample );
    if ( CurrentSampleMask != InMultisample.SampleMask )
    {
        Dispatch.SampleMaski( 0U, InMultisample.SampleMask );
        CurrentSampleMask = InMultisample.SampleMask;
    }
}

/* */

void Lumen::RHIOpenGL::FOpenGLStateCache::SetBlend ( const UInt32 InIndex, const RHI::FRHIBlendAttachmentState &InBlend ) noexcept
{
    LUMEN_ASSERT( InIndex < MaxOpenGLCommandColorAttachments );
    RHI::FRHIBlendAttachmentState &Current = CurrentBlends[InIndex];
    if ( Current == InBlend )
    {
        return;
    }

    if ( Current.WriteMask != InBlend.WriteMask )
    {
        Dispatch.ColorMaski( InIndex, WritesChannel( InBlend.WriteMask, 0U ), WritesChannel( InBlend.WriteMask, 1U ),
                             WritesChannel( InBlend.WriteMask, 2U ), WritesChannel( InBlend.WriteMask, 3U ) );
    }
    if ( InBlend.bEnabled )
    {
        Dispatch.Enablei( GlBlend, InIndex );
        Dispatch.BlendFuncSeparatei( InIndex, ToGLBlendFactor( InBlend.SourceColor ), ToGLBlendFactor( InBlend.DestinationColor ),
                                     ToGLBlendFactor( InBlend.SourceAlpha ), ToGLBlendFactor( InBlend.DestinationAlpha ) );
        Dispatch.BlendEquationSeparatei( InIndex, ToGLBlendEquation( InBlend.ColorOp ), ToGLBlendEquation( InBlend.AlphaOp ) );
    }
    else if ( Current.bEnabled )
    {
        Dispatch.Disablei( GlBlend, InIndex );
    }
    Current = InBlend;
}

/* */

const Lumen::RHI::FRHIBlendAttachmentState &Lumen::RHIOpenGL::FOpenGLStateCache::GetBlend ( const UInt32 InIndex ) const noexcept
{
    LUMEN_ASSERT( InIndex < MaxOpenGLCommandColorAttachments );
    return CurrentBlends[InIndex];
}

/* */

void Lumen::RHIOpenGL::FOpenGLStateCache::MemoryBarrier ( const GLbitfield InBarrierBits ) noexcept
{
    if ( InBarrierBits == 0U or Dispatch.MemoryBarrier == nullptr )
    {
        return;
    }
    Dispatch.MemoryBarrier( InBarrierBits );
}

/**
 * Private
 */

Lumen::TOptional<Lumen::USize> Lumen::RHIOpenGL::FOpenGLStateCache::GetTargetIndex ( const GLenum InTarget ) noexcept
{
    switch ( InTarget )
    {
    case GlUniformBuffer:
        return TOptional<USize>( 0U );
    case GlShaderStorageBuffer:
        return TOptional<USize>( 1U );
    case GlArrayBuffer:
        return TOptional<USize>( 2U );
    case GlElementArrayBuffer:
        return TOptional<USize>( 3U );
    case GlPixelUnpackBuffer:
        return TOptional<USize>( 4U );
    case GlPixelPackBuffer:
        return TOptional<USize>( 5U );
    default:
        return {};
    }
}

/* */

void Lumen::RHIOpenGL::FOpenGLStateCache::SetCullFace ( const GLenum InMode ) noexcept
{
    if ( CurrentCullMode == InMode )
    {
        return;
    }
    if ( Dispatch.CullFace != nullptr )
    {
        Dispatch.CullFace( InMode );
    }
    CurrentCullMode = InMode;
}

/* */

void Lumen::RHIOpenGL::FOpenGLStateCache::SetFrontFace ( const GLenum InMode ) noexcept
{
    if ( CurrentFrontFace == InMode )
    {
        return;
    }
    if ( Dispatch.FrontFace != nullptr )
    {
        Dispatch.FrontFace( InMode );
    }
    CurrentFrontFace = InMode;
}

/* */

void Lumen::RHIOpenGL::FOpenGLStateCache::SetPolygonMode ( const GLenum InMode ) noexcept
{
    if ( CurrentPolygonMode == InMode )
    {
        return;
    }
    Dispatch.PolygonMode( GlFrontAndBack, InMode );
    CurrentPolygonMode = InMode;
}

/* */

void Lumen::RHIOpenGL::FOpenGLStateCache::SetStencilFace ( const GLenum InFace,
                                                           RHI::FRHIStencilState &InOutCurrent,
                                                           const RHI::FRHIStencilState &InStencil,
                                                           const UInt32 InReference ) noexcept
{
    if ( InOutCurrent.Compare != InStencil.Compare or CurrentStencilReference != InReference )
    {
        Dispatch.StencilFuncSeparate( InFace, MapOpenGLCompareFunction( InStencil.Compare ),
                                      static_cast<GLint>( InReference & StencilValueMask ), StencilValueMask );
    }
    if ( InOutCurrent.FailOp != InStencil.FailOp or InOutCurrent.DepthFailOp != InStencil.DepthFailOp or
         InOutCurrent.PassOp != InStencil.PassOp )
    {
        Dispatch.StencilOpSeparate( InFace, ToGLStencilOp( InStencil.FailOp ), ToGLStencilOp( InStencil.DepthFailOp ),
                                    ToGLStencilOp( InStencil.PassOp ) );
    }
    InOutCurrent = InStencil;
}
