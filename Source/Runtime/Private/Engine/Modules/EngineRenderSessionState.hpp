/**
 * @file EngineRenderSessionState.hpp
 * @brief Private shared state and deferred-closure bookkeeping of one Runtime render session.
 */

#pragma once

#include <Engine/Modules/EngineWorldLease.hpp>
#include <Memory/SharedPtr.hpp>
#include <Renderer/Execution/Renderer.hpp>
#include <Services/RendererService.hpp>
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


            /* */

            FEngineRendererModule *Owner = nullptr;
            FRenderer Renderer;
            TSharedPtr<FWorldLease> World;

            /** @brief Techniques this session may run: the starting one plus the allowed mask, as the renderer resolved it. */
            ERenderTechniqueMask AllowedTechniques = ERenderTechniqueMask::None;

            /** @brief Integrator budget last accepted (the open one until a switch is accepted). */
            FPathTracingDesc PathTracing{};

            /** @brief Last state published on Renderer.TechniqueChanged; empty until the session announces itself. */
            TOptional<FRenderTechniqueState> PublishedTechnique;

            TAtomic<UInt64> PublicLeases{ 0ULL };
            TAtomic<Bool> bCloseRequested{ false };
            TOptional<UInt64> PendingFrame;
            TOptional<FRenderExtent3D> PendingResize;
            TOptional<UInt64> LastRequestedFrame;

            /** @brief Frame requested before the last one; the next request waits until the render thread took it. */
            UInt64 EarlierRequestedFrame = 0ULL;

            /** @brief Signature of the last frame failure already logged, for deduplication. */
            TOptional<FRendererError> LastLoggedFrameError;

            /** @brief Earliest time (platform seconds) of the next render QueueFull warning. */
            Float64 NextQueueFullLogSeconds = 0.0;

            /** @brief Earliest time (platform seconds) of the next resize QueueFull warning. */
            Float64 NextResizeQueueFullLogSeconds = 0.0;

            /** @brief Whether the provider already logged this session's first presented frame. */
            Bool bFirstFrameLogged = false;

            /** @brief Time (platform seconds) the first presented frame was seen, and the images presented by then. */
            Float64 FirstPresentSeconds = 0.0;
            UInt64 FirstPresentCount    = 0ULL;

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
