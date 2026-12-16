/**
 * @file Logger.hpp
 * @brief Definition of the Logger class
 */

#pragma once

#include <Logging/LogSink.hpp>
#include <Logging/LoggingCategory.hpp>

#include <HAL/PlatformMutex.hpp>

#include <Thread/Thread.hpp>

#include <Templates/ConditionVariable.hpp>
#include <Templates/Queue.hpp>
#include <Templates/Vector.hpp>

namespace Lumen
{

/**
 * @class FLogger
 * @brief Asynchronous Logging
 */
class CORE_EXPORT FLogger
{
public:

    /** @brief Logs a message to the console */
    template <typename... Args>
    void TLog ( const FLogCategory &Category, ELogVerbosity::Type Verbosity, FStringView Format, Args &&...InArgs ) noexcept;

    /**
     * @brief Initializes the logger and starts the worker thread.
     * @note Until this is called (or if the thread cannot be created), messages are written synchronously.
     */
    void Initialize () noexcept;

    /**
     * @brief Shuts down the logger and flushes all pending log messages.
     * @note Thread-safe. After this call, messages are written synchronously.
     */
    void Shutdown () noexcept;

    /**
     * @brief Delivers every subsequent message to InSink, after the sinks already registered.
     * @return The registration keeping the sink attached; InSink must outlive it.
     */
    [[nodiscard]] FLogSinkRegistration AddSink ( ILogSink &InSink ) noexcept;

public:

    /** @brief Gets the singleton instance of the logger. */
    static FLogger &GetInstance () noexcept;

    /** @brief Flushes a message to the console immediately without enqueuing it. */
    static void Flush ( const AnsiChar *const String ) noexcept;
    static void Flush ( const FString &String ) noexcept;

private:

    friend class FLogSinkRegistration;

    void EnqueueLogMessage ( const FLogCategory &Category, const ELogVerbosity::Type Verbosity, FString &&Message );
    void FlushLogMessages ( const FStopToken &InStopToken );
    void CoutMessage ( const FLogMessage &LogMessage ) const noexcept;

    /** @brief Writes to the console, then to the sinks; raises the termination signal for Fatal messages. */
    void Emit ( const FLogMessage &InMessage ) noexcept;
    void DispatchToSinks ( const FLogMessage &InMessage ) noexcept;
    void RemoveSink ( ILogSink &InSink ) noexcept;

private:

    FLogger () noexcept = default;
    ~FLogger ();

private:

    HAL::FPlatformMutex QueueMutex;      /**< Guards LogMessageQueue, WorkerThread and the writes to bIsAsync. */
    HAL::FPlatformMutex ShutdownMutex;   /**< Serializes concurrent Shutdown() calls. */
    FConditionVariable Condition;        /**< Manages synchronization for log message processing. */
    TQueue<FLogMessage> LogMessageQueue; /**< Holds log messages waiting to be processed. */
    FThread WorkerThread;                /**< Only access under QueueMutex. */

    HAL::FPlatformSharedMutex SinkMutex; /**< Shared while dispatching, exclusive to add or remove a sink. */
    TVector<ILogSink *> Sinks;           /**< Only access under SinkMutex. */

    TAtomic<Bool> bIsAsync{ false };
};

} // namespace Lumen

#include "Inline/Logger.inl"

#define LUMEN_LOG( Category, Verbosity, Format, ... )                                                                            \
    Lumen::FLogger::GetInstance().TLog( Category, Verbosity, Format __VA_OPT__(, ) __VA_ARGS__ )

/**
 * @note The name is converted to FStringView explicitly: FLogCategory has both an FStringView and an FString
 *       constructor, so passing a string literal directly is ambiguous.
 */
#define LUMEN_LOG_DEFINE_CATEGORY( CategoryVar, CategoryName )                                                                   \
    static const ::Lumen::FLogCategory CategoryVar( static_cast<::Lumen::FStringView>( CategoryName ) );

#define LUMEN_LOG_FATAL( Category, Format, ... )                                                                                 \
    LUMEN_LOG( Category, Lumen::ELogVerbosity::Fatal, Format __VA_OPT__(, ) __VA_ARGS__ )
#define LUMEN_LOG_ERROR( Category, Format, ... )                                                                                 \
    LUMEN_LOG( Category, Lumen::ELogVerbosity::Error, Format __VA_OPT__(, ) __VA_ARGS__ )
#define LUMEN_LOG_WARNING( Category, Format, ... )                                                                               \
    LUMEN_LOG( Category, Lumen::ELogVerbosity::Warning, Format __VA_OPT__(, ) __VA_ARGS__ )
#define LUMEN_LOG_DISPLAY( Category, Format, ... )                                                                               \
    LUMEN_LOG( Category, Lumen::ELogVerbosity::Display, Format __VA_OPT__(, ) __VA_ARGS__ )
#define LUMEN_LOG_INFO( Category, Format, ... )                                                                                  \
    LUMEN_LOG( Category, Lumen::ELogVerbosity::Info, Format __VA_OPT__(, ) __VA_ARGS__ )
#define LUMEN_LOG_VERBOSE( Category, Format, ... )                                                                               \
    LUMEN_LOG( Category, Lumen::ELogVerbosity::Verbose, Format __VA_OPT__(, ) __VA_ARGS__ )
#define LUMEN_LOG_VERY_VERBOSE( Category, Format, ... )                                                                          \
    LUMEN_LOG( Category, Lumen::ELogVerbosity::VeryVerbose, Format __VA_OPT__(, ) __VA_ARGS__ )

#ifdef LUMEN_SHOW_LOG_SHADER_TRACE
    #define LUMEN_LOG_SHADER_TRACE( Category, Format, ... ) LUMEN_LOG_VERBOSE( Category, Format __VA_OPT__(, ) __VA_ARGS__ )
#else
    #define LUMEN_LOG_SHADER_TRACE( Category, Format, ... ) ( ( void )0 )
#endif
