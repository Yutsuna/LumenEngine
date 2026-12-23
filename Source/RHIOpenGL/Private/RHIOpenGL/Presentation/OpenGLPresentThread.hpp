/**
 * @file OpenGLPresentThread.hpp
 * @brief Declares the thread that shows the images of a native window.
 */

#pragma once

#include <Core/NonCopyable.hpp>
#include <Core/NonMovable.hpp>

#include <HAL/PlatformMutex.hpp>

#include <Memory/SharedPtr.hpp>

#include <RHI/Types/RHIError.hpp>
#include <RHI/Types/RHIExtent.hpp>

#include <RHIOpenGL/Device/OpenGLContext.hpp>
#include <RHIOpenGL/Loader/GLSpec.hpp>

#include <Templates/ConditionVariable.hpp>
#include <Templates/Optional.hpp>
#include <Templates/Vector.hpp>

#include <Thread/Thread.hpp>

namespace Lumen
{

namespace RHIOpenGL
{

    /**
     * @struct FOpenGLPresentRequest
     * @brief One image to show, and the fence behind the commands that draw it.
     */
    struct FOpenGLPresentRequest final
    {
        GLuint Texture = 0U;
        RHI::FRHIExtent3D Extent{};
        Int32 SwapInterval = 1;
        GLsync Drawn       = nullptr; /**< Owned by the request: deleted once waited on. */
    };

    /**
     * @class FOpenGLPresentThread
     * @brief Copies images to a native window and swaps its buffers, from a context of its own.
     */
    class FOpenGLPresentThread final : public FNonCopyable, public FNonMovable
    {
    public:

        /** @brief Starts the thread; Unsupported when the platform cannot share a context. */
        [[nodiscard]] static TExpected<TSharedPtr<FOpenGLPresentThread>, RHI::FRHIError>
        Create ( TSharedRef<FOpenGLContext> InContext, UPtr InSurface ) noexcept;

        FOpenGLPresentThread ( TSharedRef<FOpenGLContext> InContext, UPtr InSurface, UPtr InPresentContext ) noexcept;
        /** @brief Shows what is queued, then stops. */
        ~FOpenGLPresentThread () noexcept;

    public:

        /** @brief Queues an image. Reports, once, the failure of an earlier one: the new image is then not queued. */
        [[nodiscard]] RHI::FRHIExpected Post ( const FOpenGLPresentRequest &InRequest ) noexcept;

        /** @brief Whether an image waits to be shown or is being shown. */
        [[nodiscard]] Bool IsQueued ( GLuint InTexture ) const noexcept;

        /** @brief Waits until one more image is released; returns at once when none is queued. */
        [[nodiscard]] RHI::FRHIExpected WaitForRelease () noexcept;

        /** @brief Waits until every queued image is released. */
        [[nodiscard]] RHI::FRHIExpected WaitIdle () noexcept;

    private:

        void Run ( const FStopToken &InStopToken ) noexcept;

        /** @brief Shows one image and returns once the GPU no longer reads it. */
        [[nodiscard]] RHI::FRHIExpected Show ( const FOpenGLPresentRequest &InRequest, GLuint InFramebuffer ) noexcept;

        /** @brief Waits until at most InCount images are queued. */
        [[nodiscard]] RHI::FRHIExpected WaitForCount ( USize InCount ) noexcept;

        /** @brief Returns the failure of an earlier image, once. The caller holds the lock. */
        [[nodiscard]] RHI::FRHIExpected TakeFailure () noexcept;

    private:

        TSharedRef<FOpenGLContext> Context;
        UPtr Surface        = 0U;
        UPtr PresentContext = 0U;

        mutable HAL::FPlatformMutex Mutex;
        FConditionVariable Changed;
        TVector<FOpenGLPresentRequest> Requests; /**< In order; the first one is being shown. */
        TOptional<RHI::FRHIError> Failure;
        FThread Thread; /**< Last member: it uses all the others. */
    };

} // namespace RHIOpenGL

} // namespace Lumen
