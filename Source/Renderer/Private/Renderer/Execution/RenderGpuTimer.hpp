/**
 * @file RenderGpuTimer.hpp
 * @brief Time the GPU spends on each frame, read back once the frame is over.
 */

#pragma once

#include <Memory/SharedPtr.hpp>
#include <RHI/Commands/IRHICommandList.hpp>
#include <RHI/Queries/IRHIQueryPool.hpp>
#include <RHI/Types/RHITimeline.hpp>
#include <Renderer/Execution/RenderFrameChannel.hpp>
#include <Renderer/Execution/RenderFrameTypes.hpp>
#include <Templates/Array.hpp>
#include <Templates/Optional.hpp>

namespace Lumen
{

namespace RHI
{
    class IRHIDevice;
}

/**
 * @class FRenderGpuTimer
 * @brief Puts one timestamp before and one after the commands of a frame.
 * @details It never waits and never fails a frame: a frame whose timestamps cannot be written or read is not measured.
 */
class FRenderGpuTimer final
{
public:

    /** @brief Creates the timestamps; on a device without them, the timer measures nothing. */
    [[nodiscard]] static FRenderGpuTimer Create ( RHI::IRHIDevice &InDevice ) noexcept;

public:

    /** @brief Marks the start of the frame that InCommandList records. */
    void Begin ( RHI::IRHICommandList &InCommandList ) noexcept;

    /** @brief Marks its end. */
    void End ( RHI::IRHICommandList &InCommandList ) noexcept;

    /** @brief Tells the timeline value the marked frame was submitted with. */
    void Commit ( UInt64 InValue ) noexcept;

    /** @brief Drops every mark, after a frame that was recorded but not submitted. */
    void Discard () noexcept;

    /** @brief Adds the measured frames that are over at InCompleted to the GPU counters of InOutStatus. */
    void Collect ( RHI::FRHITimelineValue InCompleted, FRenderFrameStatus &InOutStatus ) noexcept;

private:

    /** @brief A start and an end. */
    static constexpr USize MarksPerFrame = 2ULL;

    FRenderGpuTimer ( TOptional<TSharedRef<RHI::IRHIQueryPool>> InPool, UInt64 InNanosecondsPerTick ) noexcept;

    /** @brief Writes one timestamp of the current slot; false when the device refuses it. */
    [[nodiscard]] Bool Mark ( RHI::IRHICommandList &InCommandList, USize InMark ) noexcept;

private:

    /** @brief Two timestamps per slot; empty without support. */
    TOptional<TSharedRef<RHI::IRHIQueryPool>> Pool;
    UInt64 NanosecondsPerTick = 0ULL;
    /** @brief Timeline value of the frame each slot waits for; empty when the slot is free. */
    TArray<TOptional<UInt64>, FRenderFrameChannel::SlotCount> Slots;
    USize SlotIndex = 0ULL;
    Bool bMarked    = false;
};

} // namespace Lumen
