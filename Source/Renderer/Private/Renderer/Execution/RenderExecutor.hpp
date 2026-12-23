/**
 * @file RenderExecutor.hpp
 * @brief Dedicated single-thread render command executor.
 */

#pragma once

#include <RendererExport.hpp>

#include <Core/NonCopyable.hpp>
#include <Core/NonMovable.hpp>
#include <HAL/PlatformMutex.hpp>
#include <Memory/UniquePtr.hpp>
#include <Renderer/Execution/RenderFrameTypes.hpp>
#include <Templates/ConditionVariable.hpp>
#include <Templates/Expected.hpp>
#include <Templates/Optional.hpp>
#include <Thread/Thread.hpp>
#include <Thread/TripleBuffer.hpp>

namespace Lumen
{

namespace Thread
{
    template <typename Type> class TMPSCQueue;
}

/**
 * @struct FRenderExecutorDesc
 * @brief Bounded command capacity reserved once at executor startup.
 */
struct FRenderExecutorDesc
{
    USize CommandCapacity = 64ULL;
    FRenderExtent3D InitialExtent{ 1U, 1U, 1U };
};

/**
 * @enum ERenderExecutorError
 * @brief Structured startup and enqueue failures of the render executor.
 */
enum class ERenderExecutorError : UInt8
{
    InvalidCapacity,
    AlreadyRunning,
    NotRunning,
    QueueFull,
    QueueCreationFailed,
    ThreadCreationFailed,
};

/**
 * @class IRenderCommandHandler
 * @brief Handles one render command on the render thread.
 */
class RENDERER_EXPORT IRenderCommandHandler
{
public:

    virtual ~IRenderCommandHandler () noexcept = default;

    /** @brief Executes one command on the render thread and updates its working status. */
    virtual void HandleRenderCommand ( const FRenderCommand &InCommand, FRenderFrameStatus &InOutStatus ) noexcept = 0;

    /**
     * @brief Called on the render thread when no command is left to handle.
     * @details Lets the handler follow work still in flight. It may block for a short, bounded time.
     * @return True to be called again before the thread sleeps until the next command.
     */
    [[nodiscard]] virtual Bool HandleIdle ( FRenderFrameStatus &InOutStatus ) noexcept;
};

/**
 * @class FRenderExecutor
 * @brief Owns the render thread and dispatches commands to a handler.
 */
class RENDERER_EXPORT FRenderExecutor final : public FNonCopyable, public FNonMovable
{
public:

    FRenderExecutor () noexcept;
    ~FRenderExecutor () noexcept;

    /** @brief Starts one render thread. The handler must outlive Stop/Join and the executor. */
    [[nodiscard]] TExpected<void, ERenderExecutorError> Start ( const FRenderExecutorDesc &InDesc,
                                                                IRenderCommandHandler &InHandler ) noexcept;
    /**
     * @brief Enqueues a bounded POD command without allocating.
     * @return NotRunning once stop has been requested or the executor has been joined.
     */
    [[nodiscard]] TExpected<void, ERenderExecutorError> Enqueue ( const FRenderCommand &InCommand ) noexcept;
    /**
     * @brief Requests termination after already queued commands have been drained.
     * @details Clears IsRunning immediately so no producer can enqueue into a queue
     *          that the worker will never drain again. Idempotent.
     */
    void RequestStop () noexcept;
    /** @brief Requests stop if needed, joins the worker, publishes the final status and releases queue storage. */
    void Join () noexcept;

    /** @return True only while the executor still accepts commands. */
    [[nodiscard]] Bool IsRunning () const noexcept;
    /** @brief Promotes the latest status. Only one reader thread may call this function. */
    void SwapStatusBuffers () noexcept;
    /** @brief Reads the currently promoted, immutable status snapshot. */
    [[nodiscard]] const FRenderFrameStatus &GetStatus () const noexcept;
    /**
     * @brief Publishes the latest frame diagnostic (render thread → promoted snapshot channel).
     * @details Written by the handler after a command completes; promoted together with the
     *          status by `SwapStatusBuffers()`. Empty means no failure in the last command.
     */
    void SetLastError ( TOptional<FRendererError> InError ) noexcept;
    /** @return The currently promoted frame diagnostic; valid until the next promotion. */
    [[nodiscard]] const TOptional<FRendererError> &GetLastError () const noexcept;

private:

    void Run ( FStopToken InStopToken ) noexcept;
    void SignalWork () noexcept;
    void PublishStatus () noexcept;
    void PublishStatusLocked () noexcept;
    /** @brief Copies the status of the worker into the shared one and publishes it. */
    void PublishWorkerStatus ( const FRenderFrameStatus &InStatus ) noexcept;

private:

    TUniquePtr<Thread::TMPSCQueue<FRenderCommand>> Commands;
    FThread WorkerThread;
    IRenderCommandHandler *Handler = nullptr;

    HAL::FPlatformMutex WakeMutex;
    FConditionVariable WakeCondition;
    Bool bWorkAvailable = false;
    TAtomic<Bool> bStopRequested{ false };

    TAtomic<Bool> bRunning{ false };
    /** @brief Producers currently inside Enqueue; Join waits for zero before releasing queue storage. */
    TAtomic<USize> ActiveProducers{ 0ULL };
    TAtomic<UInt64> RejectedCommandCount{ 0ULL };

    /** @brief Serializes every mutation and publication of WorkingStatus, including from rejecting producers. */
    HAL::FPlatformMutex StatusMutex;
    FRenderFrameStatus WorkingStatus{};
    Thread::TTripleBuffer<FRenderFrameStatus> StatusBuffer;
    Thread::TTripleBuffer<TOptional<FRendererError>> LastErrorBuffer;
};

} // namespace Lumen
