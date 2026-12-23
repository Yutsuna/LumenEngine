/**
 * @file IOpenGLPlatformContext.hpp
 * @brief Declares the platform-neutral native OpenGL context seam.
 */

#pragma once

#include <Core/CoreTypes.hpp>

#include <RHI/Types/RHIError.hpp>

#include <RHIOpenGL/Loader/GLSpec.hpp>

#include <Templates/Optional.hpp>

namespace Lumen
{

namespace RHIOpenGL
{

    /**
     * @class IOpenGLPlatformContext
     * @brief Owns a native headless context and resolves its OpenGL entry points.
     * @details The context is created and made current by the thread that calls
     *          Initialize; no other thread may use it concurrently.
     */
    class IOpenGLPlatformContext
    {
    public:

        virtual ~IOpenGLPlatformContext () noexcept = default;

    public:

        /** @brief Creates a 4.6 core context and makes it current on this thread. */
        [[nodiscard]] virtual TExpected<void, RHI::FRHIError> Initialize ( Bool bEnableDebug ) noexcept = 0;

        /** @brief Releases the current context and destroys all native objects. */
        virtual void Shutdown () noexcept = 0;

        /** @brief Restores the context as current on this thread. */
        [[nodiscard]] virtual TExpected<void, RHI::FRHIError> MakeCurrent () noexcept = 0;

        /** @brief Creates a native presentation surface from the context's native window descriptor. */
        [[nodiscard]] virtual TExpected<UPtr, RHI::FRHIError> CreateWindowSurface () noexcept = 0;

        /** @brief Releases a native presentation surface; called on the GL thread. */
        virtual void DestroyWindowSurface ( UPtr InSurface ) noexcept = 0;

        /** @brief Makes a native presentation surface current on the GL thread. */
        [[nodiscard]] virtual TExpected<void, RHI::FRHIError> MakeSurfaceCurrent ( UPtr InSurface ) noexcept = 0;

        /** @brief Presents a native presentation surface with the requested swap interval. */
        [[nodiscard]] virtual TExpected<void, RHI::FRHIError> SwapBuffers ( UPtr InSurface, Int32 InSwapInterval ) noexcept = 0;

        /**
         * @brief Creates a second context that shares the textures and the fences of this one; called on the GL thread.
         * @return The context, to be made current on the thread that presents; Unsupported unless the platform overrides it.
         */
        [[nodiscard]] virtual TExpected<UPtr, RHI::FRHIError> CreatePresentContext () noexcept;

        /** @brief Deletes a presentation context that is current nowhere; called on the GL thread. */
        virtual void DestroyPresentContext ( UPtr InContext ) noexcept;

        /** @brief Makes a presentation context current on the calling thread for a surface; two zeros release it. */
        [[nodiscard]] virtual TExpected<void, RHI::FRHIError> MakePresentContextCurrent( UPtr, UPtr ) noexcept;

        /** @brief Swaps the buffers of the surface the calling thread's presentation context is current for. */
        [[nodiscard]] virtual TExpected<void, RHI::FRHIError> SwapPresentSurface( UPtr, Int32 ) noexcept;

        /** @return Address of a named OpenGL entry point, or empty when unavailable. */
        [[nodiscard]] virtual TOptional<UPtr> ResolveProcedure ( FStringView InName ) const noexcept = 0;

    private:

        [[nodiscard]] static RHI::FRHIError MakePresentContextUnsupported () noexcept;
    };

} // namespace RHIOpenGL

} // namespace Lumen

#include "Inline/IOpenGLPlatformContext.inl"
