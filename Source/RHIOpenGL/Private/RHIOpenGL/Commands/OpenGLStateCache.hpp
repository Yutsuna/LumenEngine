/**
 * @file OpenGLStateCache.hpp
 * @brief Declares redundant-state elimination for replayed OpenGL state.
 */

#pragma once

#include <Core/NonCopyable.hpp>
#include <Core/NonMovable.hpp>

#include <Templates/Array.hpp>
#include <Templates/Optional.hpp>
#include <Templates/Vector.hpp>

#include <RHI/Pipelines/RHIBlendState.hpp>
#include <RHI/Pipelines/RHIDepthStencilState.hpp>
#include <RHI/Pipelines/RHIMultisampleState.hpp>
#include <RHI/Pipelines/RHIRasterizerState.hpp>

#include <RHIOpenGL/Commands/OpenGLCommandStreamOpcodes.hpp>
#include <RHIOpenGL/Loader/GLDispatchTable.hpp>
#include <RHIOpenGL/Loader/GLSpec.hpp>

namespace Lumen
{

namespace RHIOpenGL
{

    /**
     * @class FOpenGLStateCache
     * @brief Mirrors the small set of global GL state touched by command replay.
     * @details Instances must only be used from the device GL executor thread.
     */
    class FOpenGLStateCache final : public FNonCopyable, public FNonMovable
    {
    public:

        explicit FOpenGLStateCache ( const FGLDispatchTable &InDispatch ) noexcept;

        ~FOpenGLStateCache () noexcept;

    public:

        /**
         * @brief Makes the next binding of every object reach GL.
         * @details GL gives the name of a deleted object to a new one, so a binding known by its name may be the one of an
         *          object that is gone. Objects are only deleted between two streams: each stream starts by forgetting.
         */
        void ForgetBindings () noexcept;

        void UseProgram ( GLuint InProgram ) noexcept;
        void BindVertexArray ( GLuint InVertexArray ) noexcept;

        void BindBufferBase ( GLenum InTarget, GLuint InIndex, GLuint InBuffer ) noexcept;
        void BindBuffer ( GLenum InTarget, GLuint InBuffer ) noexcept;
        void BindTextureUnit ( GLuint InUnit, GLuint InTexture ) noexcept;
        void BindSampler ( GLuint InUnit, GLuint InSampler ) noexcept;

        void SetViewport ( Int32 InX, Int32 InY, GLsizei InWidth, GLsizei InHeight ) noexcept;
        void SetDepthRange ( Float32 InMinimum, Float32 InMaximum ) noexcept;
        void SetScissor ( Bool InbEnabled, Int32 InX, Int32 InY, GLsizei InWidth, GLsizei InHeight ) noexcept;

        void Enable ( GLenum InCapability ) noexcept;
        void Disable ( GLenum InCapability ) noexcept;
        void SetEnabled ( GLenum InCapability, Bool InbEnabled ) noexcept;

        /** @brief Applies the fill, the culling, the winding, the depth clipping and the depth bias of a pipeline. */
        void SetRasterizer ( const RHI::FRHIRasterizerState &InRasterizer ) noexcept;

        /** @brief Offsets the depth of every polygon, whatever its fill mode; two zeros turn the offset off. */
        void SetDepthBias ( Float32 InConstant, Float32 InSlope ) noexcept;

        /**
         * @brief Applies the depth and stencil tests of a pipeline.
         * @details A pipeline does not author a stencil reference: it starts from zero, not from the previous one's.
         */
        void SetDepthStencil ( const RHI::FRHIDepthStencilState &InDepthStencil ) noexcept;

        /** @brief Changes the reference of both faces, and keeps their comparison and operations. */
        void SetStencilReference ( UInt32 InReference ) noexcept;

        /** @brief Opens or closes depth writes; GL applies it to the clears too. */
        void SetDepthWrite ( Bool InbEnabled ) noexcept;

        /** @return Whether depth writes are open. */
        [[nodiscard]] Bool IsDepthWritten () const noexcept;

        /** @brief Applies the sample mask and the alpha coverage of a pipeline. */
        void SetMultisample ( const RHI::FRHIMultisampleState &InMultisample ) noexcept;

        /** @brief Applies the blending and the write mask of color attachment InIndex. */
        void SetBlend ( UInt32 InIndex, const RHI::FRHIBlendAttachmentState &InBlend ) noexcept;

        /** @return The blending and the write mask last applied to color attachment InIndex. */
        [[nodiscard]] const RHI::FRHIBlendAttachmentState &GetBlend ( UInt32 InIndex ) const noexcept;

        void MemoryBarrier ( GLbitfield InBarrierBits ) noexcept;

    private:

        struct FCapabilityState
        {
            GLenum Capability = GlNone;
            Bool bEnabled     = false;
        };

    private:

        [[nodiscard]] static TOptional<USize> GetTargetIndex ( GLenum InTarget ) noexcept;

        void SetCullFace ( GLenum InMode ) noexcept;
        void SetFrontFace ( GLenum InMode ) noexcept;
        void SetPolygonMode ( GLenum InMode ) noexcept;

        /** @brief Applies one face; the caller stores InReference once both faces have it. */
        void SetStencilFace ( GLenum InFace,
                              RHI::FRHIStencilState &InOutCurrent,
                              const RHI::FRHIStencilState &InStencil,
                              UInt32 InReference ) noexcept;

    private:

        const FGLDispatchTable &Dispatch;
        GLuint CurrentProgram                        = 0U;
        GLuint CurrentVertexArray                    = 0U;
        GLenum CurrentCullMode                       = GlNone;
        GLenum CurrentFrontFace                      = GlNone;
        GLenum CurrentPolygonMode                    = GlFill;
        TArray<TArray<GLuint, 32U>, 6U> BoundBuffers = {};
        TArray<GLuint, 32U> BoundTextures            = {};
        TArray<GLuint, 32U> BoundSamplers            = {};
        Int32 CurrentViewport[4]                     = { 0, 0, 0, 0 };
        Int32 CurrentScissor[4]                      = { 0, 0, 0, 0 };
        Float32 CurrentDepthRange[2]                 = { 0.0F, 1.0F };
        Float32 CurrentDepthBias[2]                  = { 0.0F, 0.0F };
        UInt32 CurrentStencilReference               = 0U;
        UInt32 CurrentSampleMask                     = ~0U;
        TVector<FCapabilityState> Capabilities;

        /** NOTE: The defaults are GL's initial state: blending off, every channel written. */
        RHI::FRHIBlendAttachmentState CurrentBlends[MaxOpenGLCommandColorAttachments] = {};

        /** NOTE: GL's initial state too, which is not the default of the RHI: depth writes open, nearer passes. */
        RHI::FRHIDepthStencilState CurrentDepthStencil{
            .bDepthWrite = true, .DepthCompare = RHI::ERHICompareFunction::Less, .Front = {}, .Back = {} };
    };

} // namespace RHIOpenGL

} // namespace Lumen
