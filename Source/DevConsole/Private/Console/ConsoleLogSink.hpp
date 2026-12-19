/**
 * @file ConsoleLogSink.hpp
 * @brief Carries log messages from any thread to the console, without allocating.
 */

#pragma once

#include <Core/CoreTypes.hpp>

#include <Logging/LogSink.hpp>

#include <String/StringView.hpp>

#include <Templates/Array.hpp>
#include <Templates/Optional.hpp>

#include <Thread/MPSCQueue.hpp>

namespace Lumen
{

namespace DevConsole
{

    /**
     * @struct FConsoleLogLine
     * @brief One formatted log message in fixed storage, so that queueing it allocates nothing.
     */
    struct FConsoleLogLine final
    {
        static constexpr USize Capacity = 512ULL;

        TArray<AnsiChar, Capacity> Text{};
        UInt16 Length = 0U;

        [[nodiscard]] FStringView GetText () const noexcept;
    };

    /**
     * @class FConsoleLogSink
     * @brief Log sink queueing "[time] Category: Verbosity: message" lines for the console to drain.
     * @details Receive runs on any logging thread; Pop and TakeDroppedCount belong to the console.
     *          A message longer than a line is cut on a character boundary; a full queue drops the
     *          message and counts it.
     */
    class FConsoleLogSink final : public ILogSink
    {
    public:

        /** @brief Sizes the queue; false when InCapacity is zero or the memory is not available. */
        [[nodiscard]] Bool Initialize ( USize InCapacity ) noexcept;

        void Receive ( const FLogMessage &InMessage ) noexcept override;

        [[nodiscard]] TOptional<FConsoleLogLine> Pop () noexcept;

        /** @brief The messages dropped since the previous call. */
        [[nodiscard]] UInt64 TakeDroppedCount () noexcept;

    private:

        Thread::TMPSCQueue<FConsoleLogLine> Queue;
        TAtomic<UInt64> Dropped{ 0ULL };
    };

} // namespace DevConsole

} // namespace Lumen
