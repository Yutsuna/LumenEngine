/**
 * @file RenderFrameChannel.hpp
 * @brief One graphics submission channel: queue, allocator, command list and frame timeline.
 */

#pragma once

#include <Memory/SharedPtr.hpp>
#include <RHI/Commands/IRHICommandAllocator.hpp>
#include <RHI/Commands/IRHICommandList.hpp>
#include <RHI/Queue/IRHIQueue.hpp>
#include <RHI/Queue/RHISubmitDesc.hpp>
#include <RHI/Synchronization/IRHISemaphore.hpp>
#include <Renderer/Execution/RenderFrameTypes.hpp>
#include <Templates/Expected.hpp>

namespace Lumen
{

namespace RHI
{
    class IRHIDevice;
}

/**
 * @class FRenderFrameChannel
 * @brief Submits one frame at a time and tracks its timeline completion.
 * @details The submit description is reused across frames; its vectors keep their capacity.
 */
class FRenderFrameChannel final
{
public:

    /** @brief Creates the queue, allocator, command list and timeline semaphore. */
    [[nodiscard]] static TExpected<FRenderFrameChannel, FRendererError> Create ( RHI::IRHIDevice &InDevice ) noexcept;

    FRenderFrameChannel ( const FRenderFrameChannel & )           = delete;
    FRenderFrameChannel &operator=( const FRenderFrameChannel & ) = delete;
    FRenderFrameChannel ( FRenderFrameChannel && )                = default;
    FRenderFrameChannel &operator=( FRenderFrameChannel && )      = default;
    ~FRenderFrameChannel ()                                       = default;

public:

    [[nodiscard]] RHI::IRHIQueue &GetQueue () const noexcept;
    [[nodiscard]] RHI::IRHICommandList &GetCommandList () const noexcept;
    /** @brief Timeline value of the last accepted submission. */
    [[nodiscard]] UInt64 GetPreviousValue () const noexcept;
    [[nodiscard]] Bool HasSubmitted () const noexcept;

    /** @brief Waits for the last accepted submission; a `Timeout` code means still pending, not failed. */
    [[nodiscard]] RHI::FRHIExpected WaitPrevious ( Float32 InTimeoutSeconds ) noexcept;
    /** @brief Zero-timeout completion probe for one timeline value; `Timeout` code means still pending. */
    [[nodiscard]] RHI::FRHIExpected IsComplete ( UInt64 InValue ) noexcept;

    /** @brief Recycles the command allocator once the queue completed past it. */
    [[nodiscard]] TExpected<void, FRendererError> ResetAllocator () noexcept;
    /** @brief Adopts the queue progress after control-time uploads, before the first frame. */
    void SyncTimeline () noexcept;

    /**
     * @brief Submits the recorded command list and returns its timeline completion value.
     * @param InAcquireSemaphore Optional swapchain acquire wait.
     * @param InPresentSemaphore Optional binary semaphore signaled for Present.
     */
    [[nodiscard]] TExpected<UInt64, FRendererError> Submit ( const TSharedPtr<RHI::IRHISemaphore> &InAcquireSemaphore,
                                                             const TSharedPtr<RHI::IRHISemaphore> &InPresentSemaphore ) noexcept;

private:

    FRenderFrameChannel ( TSharedRef<RHI::IRHIQueue> InQueue,
                          TSharedRef<RHI::IRHICommandAllocator> InAllocator,
                          TSharedRef<RHI::IRHICommandList> InCommandList,
                          TSharedRef<RHI::IRHISemaphore> InTimeline ) noexcept;

private:

    TSharedRef<RHI::IRHIQueue> Queue;
    TSharedRef<RHI::IRHICommandAllocator> Allocator;
    TSharedRef<RHI::IRHICommandList> CommandList;
    TSharedRef<RHI::IRHISemaphore> Timeline;
    /** @brief Reused submit description; its vectors keep their capacity across frames. */
    RHI::FRHISubmitDesc SubmitDesc{};
    UInt64 PreviousValue = 0ULL;
    Bool bHasSubmitted   = false;
};

} // namespace Lumen
