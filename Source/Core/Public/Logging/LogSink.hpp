/**
 * @file LogSink.hpp
 * @brief Log message record, sink interface and RAII sink registration.
 */

#pragma once

#include <Core/CoreTypes.hpp>
#include <Core/NonCopyable.hpp>
#include <CoreExport.hpp>

#include <Logging/LoggingCategory.hpp>

#include <String/String.hpp>

namespace Lumen
{

class FLogger;

/**
 * @struct FLogMessage
 * @brief One formatted log message as written to the console and delivered to sinks.
 */
struct FLogMessage
{
    FLogCategory Category;
    ELogVerbosity::Type Verbosity;
    FString Message;
    Float64 Timestamp;
};

/**
 * @class ILogSink
 * @brief Receives every formatted message after the console write.
 * @details Invoked on the logger worker (asynchronous mode) or on the logging thread (synchronous mode), so Receive
 *          may run concurrently with itself. Implementations must not block, and must not add or remove a sink from
 *          Receive. A message logged from within Receive reaches the console only, never the sinks.
 */
class CORE_EXPORT ILogSink
{
public:

    virtual ~ILogSink () noexcept = default;

    /** @brief Handles one message; the reference is only valid for the duration of the call. */
    virtual void Receive ( const FLogMessage &InMessage ) noexcept = 0;
};

/**
 * @class FLogSinkRegistration
 * @brief Move-only RAII registration returned by FLogger::AddSink.
 * @details Releasing it blocks until no Receive runs, so the sink may be destroyed right after.
 */
class CORE_EXPORT FLogSinkRegistration final : public FNonCopyable
{
public:

    FLogSinkRegistration () noexcept = default;
    FLogSinkRegistration ( FLogSinkRegistration &&InOther ) noexcept;
    FLogSinkRegistration &operator=( FLogSinkRegistration &&InOther ) noexcept;
    ~FLogSinkRegistration () noexcept;

    /** @brief Unregisters the sink; no-op when empty. */
    void Reset () noexcept;

private:

    friend class FLogger;

    explicit FLogSinkRegistration ( ILogSink &InSink ) noexcept;

private:

    ILogSink *Sink = nullptr;
};

} // namespace Lumen
