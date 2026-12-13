/**
 * @file EngineRenderSessionState.hpp
 * @brief Private shared state and deferred-closure bookkeeping of one Runtime render session.
 */

#pragma once

#include <Engine/Modules/EngineWorldLease.hpp>
#include <Memory/SharedPtr.hpp>
#include <Renderer/Execution/Renderer.hpp>
#include <Templates/Optional.hpp>

namespace Lumen
{

namespace Runtime
{
    class FEngineRendererModule;

    namespace Internal
    {
        /**
         * @struct FRenderSessionState
         * @brief Owns renderer resources until the provider drains the last public lease release.
         */
        struct FRenderSessionState
        {
            void RetainPublicLease () noexcept;
            void ReleasePublicLease () noexcept;
            void RequestClose () noexcept;
            [[nodiscard]] Bool IsCloseRequested () const noexcept;

            FEngineRendererModule *Owner = nullptr;
            FRenderer Renderer;
            TSharedPtr<FWorldLease> World;
            /** @brief Session shading technique, fixed at open; gates the forward-pass diagnostics below. */
            ERenderTechnique Technique = ERenderTechnique::Raster;
            TAtomic<UInt64> PublicLeases{ 0ULL };
            TAtomic<Bool> bCloseRequested{ false };
            TOptional<UInt64> PendingFrame;
            TOptional<FRenderExtent3D> PendingResize;
            TOptional<UInt64> LastRequestedFrame;
            /** @brief Signature of the last frame failure already logged, for deduplication. */
            TOptional<FRendererError> LastLoggedFrameError;
            /** @brief Earliest time (platform seconds) of the next render QueueFull warning. */
            Float64 NextQueueFullLogSeconds = 0.0;
            /** @brief Earliest time (platform seconds) of the next resize QueueFull warning. */
            Float64 NextResizeQueueFullLogSeconds = 0.0;
            /** @brief Whether the provider already logged this session's first presented frame. */
            Bool bFirstFrameLogged = false;
            /** @brief Whether the provider already logged a missing forward pass for this mesh-bearing session. */
            Bool bMissingForwardPassLogged = false;
            /** @brief Whether the provider already logged the current proxy-rejection episode. */
            Bool bProxyRejectionLogged = false;
            /** @brief Whether the provider already logged this session's first headless readback. */
            Bool bFirstReadbackLogged = false;
        };
    } // namespace Internal

} // namespace Runtime

} // namespace Lumen
