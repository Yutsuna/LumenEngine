/**
 * @file RHIDeferredReleaseQueue.hpp
 * @brief Declares timeline-gated thread-safe retirement.
 */

#pragma once

#include <HAL/PlatformMutex.hpp>
#include <RHI/Types/RHIError.hpp>
#include <RHI/Types/RHITimeline.hpp>
#include <RHIExport.hpp>
#include <Templates/Function.hpp>
#include <Templates/Vector.hpp>

namespace Lumen
{

namespace RHI
{

    /**
     * @class FRHIDeferredReleaseQueue
     * @brief Thread-safe queue for deferred release of resources.
     */
    class RHI_EXPORT FRHIDeferredReleaseQueue final
    {
    public:

        /** @brief Creates an empty queue with no retirement entries. */
        FRHIDeferredReleaseQueue () noexcept = default;

        /** @brief Drains remaining callbacks before destruction. */
        ~FRHIDeferredReleaseQueue () noexcept;

        /** @brief Takes ownership of a callback until completion or Drain. */
        FRHIExpected Enqueue ( FRHITimelineValue InRequired, TFunction<void()> InRelease ) noexcept;

        /** @brief Invokes completed callbacks outside the queue lock and returns their count. */
        USize Poll ( FRHITimelineValue InCompleted ) noexcept;

        /** @brief Invokes every remaining callback in FIFO order. */
        USize Drain () noexcept;

        /** @brief Drains and rejects subsequent Enqueue calls. */
        void Shutdown () noexcept;

    private:

        struct FEntry
        {
            FRHITimelineValue Required;
            TFunction<void()> Release;
        };

        TVector<FEntry> Entries;
        Bool bShutdown = false;
        mutable HAL::FPlatformRecursiveSharedMutex Mutex;
    };
} // namespace RHI

} // namespace Lumen
