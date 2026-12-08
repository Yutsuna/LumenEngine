/**
 * @file EngineRenderSessionState.hpp
 * @brief Private shared state of one Runtime render session.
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
        struct FRenderSessionState
        {
            FEngineRendererModule *Owner = nullptr;
            FRenderer Renderer;
            TSharedPtr<FWorldLease> World;
            TOptional<UInt64> PendingFrame;
            TOptional<FRenderExtent3D> PendingResize;
            TOptional<UInt64> LastRequestedFrame;
            /** @brief Signature of the last frame failure already logged, for deduplication. */
            TOptional<FRendererError> LastLoggedFrameError;
        };
    } // namespace Internal

} // namespace Runtime

} // namespace Lumen
