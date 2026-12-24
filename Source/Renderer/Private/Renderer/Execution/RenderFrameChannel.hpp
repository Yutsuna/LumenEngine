/**
 * @file RenderFrameChannel.hpp
 * @brief One graphics submission channel: queue, command lists and frame timeline.
 */

#pragma once

#include <Memory/SharedPtr.hpp>
#include <RHI/Commands/IRHICommandAllocator.hpp>
#include <RHI/Commands/IRHICommandList.hpp>
#include <RHI/Queue/IRHIQueue.hpp>
#include <RHI/Queue/RHISubmitDesc.hpp>
#include <RHI/Synchronization/IRHISemaphore.hpp>
#include <Renderer/Execution/RenderFrameTypes.hpp>
#include <Templates/Array.hpp>
#include <Templates/Expected.hpp>

namespace Lumen
{

namespace RHI
{
    class IRHIDevice;
}

/**
 * @class FRenderFrameChannel
 * @brief Submits the frames and tracks their timeline completion.
 * @details Two command lists take turns, so one frame can be recorded while the GPU still runs the one before. The submit
 *          description is reused across frames; its vectors keep their capacity.
 */
class FRenderFrameChannel final
{
public:

    /** @brief One frame on the GPU and one ready behind it; more would only add latency. */
    static constexpr USize SlotCount = 2ULL;

public:

    /** @brief Creates the queue, the command lists with their allocators, and the timeline semaphore. */
    [[nodiscard]] static TExpected<FRenderFrameChannel, FRendererError> Create ( RHI::IRHIDevice &InDevice ) noexcept;

    FRenderFrameChannel ( const FRenderFrameChannel & )           = delete;
    FRenderFrameChannel &operator=( const FRenderFrameChannel & ) = delete;
    FRenderFrameChannel ( FRenderFrameChannel && )                = default;
    FRenderFrameChannel &operator=( FRenderFrameChannel && )      = default;
    ~FRenderFrameChannel ()                                       = default;

public:

    [[nodiscard]] RHI::IRHIQueue &GetQueue () const noexcept;
    /** @brief Command list of the next submission. */
    [[nodiscard]] RHI::IRHICommandList &GetCommandList () const noexcept;
    /** @brief Timeline value of the last accepted submission. */
    [[nodiscard]] UInt64 GetPreviousValue () const noexcept;
    /** @brief Timeline value to reach before GetCommandList can be recorded again; older than the last submission. */
    [[nodiscard]] UInt64 GetReusableValue () const noexcept;
    [[nodiscard]] Bool HasSubmitted () const noexcept;

    /** @brief Waits for the last accepted submission; a `Timeout` code means still pending, not failed. */
    [[nodiscard]] RHI::FRHIExpected WaitPrevious ( Float32 InTimeoutSeconds ) noexcept;
    /** @brief Waits for one timeline value; zero only probes it. A `Timeout` code means still pending, not failed. */
    [[nodiscard]] RHI::FRHIExpected WaitFor ( UInt64 InValue, Float32 InTimeoutSeconds ) noexcept;

    /** @brief Recycles the allocator of GetCommandList once the queue completed past it. */
    [[nodiscard]] TExpected<void, FRendererError> ResetAllocator () noexcept;
    /** @brief Adopts the queue progress after control-time uploads, before the first frame. */
    void SyncTimeline () noexcept;

    /**
     * @brief Submits the recorded command list and returns its timeline completion value.
     * @param InAcquireSemaphore Optional swapchain acquire wait.
     */
    [[nodiscard]] TExpected<UInt64, FRendererError> Submit ( const TSharedPtr<RHI::IRHISemaphore> &InAcquireSemaphore ) noexcept;

private:

    /**
     * @struct FSlot
     * @brief One command list, its allocator and the last value it was submitted with.
     */
    struct FSlot final
    {
        TSharedRef<RHI::IRHICommandAllocator> Allocator;
        TSharedRef<RHI::IRHICommandList> CommandList;
        UInt64 Value = 0ULL;
    };

    [[nodiscard]] static TExpected<FSlot, FRendererError> CreateSlot ( RHI::IRHIDevice &InDevice ) noexcept;

    FRenderFrameChannel ( TSharedRef<RHI::IRHIQueue> InQueue,
                          TArray<FSlot, SlotCount> InSlots,
                          TSharedRef<RHI::IRHISemaphore> InTimeline ) noexcept;

private:

    TSharedRef<RHI::IRHIQueue> Queue;
    TArray<FSlot, SlotCount> Slots;
    TSharedRef<RHI::IRHISemaphore> Timeline;
    /** @brief Reused submit description; its vectors keep their capacity across frames. */
    RHI::FRHISubmitDesc SubmitDesc{};
    USize SlotIndex      = 0ULL;
    UInt64 PreviousValue = 0ULL;
    Bool bHasSubmitted   = false;
};

} // namespace Lumen
