/**
 * @file Logger.cpp
 * @brief Implementation of the Logger class.
 */

#include <Core/CoreDefinitions.hpp>

#include <Core/CoreTypes.hpp>

#include <Logging/Logger.hpp>
#include <Logging/LoggerPlatform.hpp>

#include <Meta/Reflection.hpp>

#include <Algo/Find.hpp>
#include <Algo/ForEach.hpp>

#include <HAL/LockGuard.hpp>
#include <HAL/PlatformSignal.hpp>
#include <HAL/PlatformTime.hpp>

#include <print>

namespace Lumen
{

/**
 * Private
 */

namespace
{

    /** @brief Set while this thread runs sink callbacks, to keep their own messages out of the sinks. */
    thread_local Bool bInSinkDispatch = false;

    /**
     * @brief ANSI color for a verbosity level. Kept local to the logger: it is a console
     *        presentation detail, not metadata about the ELogVerbosity enum itself.
     */
    constexpr const AnsiChar *ColorForVerbosity ( const ELogVerbosity::Type InVerbosity ) noexcept
    {
        switch ( InVerbosity )
        {
        case ELogVerbosity::Fatal:
        case ELogVerbosity::Error:
            return "\033[31m";
        case ELogVerbosity::Warning:
            return "\033[33m";
        case ELogVerbosity::Display:
            return "\033[37m";
        case ELogVerbosity::Info:
            return "\033[90m";
        case ELogVerbosity::Verbose:
            return "\033[34m";
        case ELogVerbosity::VeryVerbose:
            return "\033[36m";
        default:
            return "\033[0m";
        }
    }

} // namespace

/**
 * Public
 */

FLogger &FLogger::GetInstance () noexcept
{
    static FLogger Instance;

    return Instance;
}

/* */

void FLogger::Initialize () noexcept
{
    const HAL::TLockGuard<HAL::FPlatformMutex> Lock( QueueMutex );

    if ( WorkerThread.IsJoinable() )
    {
        return;
    }
    WorkerThread = FThread( [this] ( const FStopToken &Token )
    {
        FlushLogMessages( Token );
    } );
    bIsAsync.store( WorkerThread.IsJoinable() );
}

/* */

void FLogger::Flush ( const AnsiChar *const String ) noexcept
{
    /**
     * INFO: Flush stdout before writing to it to avoid overwriting earlier log lines.
     */
    std::fflush( stdout );

    Internal::WriteStdout( String, std::char_traits<AnsiChar>::length( String ) );
}

/* */

void FLogger::Flush ( const FString &String ) noexcept
{
    Flush( String.c_str() );
}

/* */

FLogger::~FLogger ()
{
    Shutdown();
}

/* */

void FLogger::Shutdown () noexcept
{
    /**
     * INFO: Serialize concurrent callers to avoid race conditions.
     */
    const HAL::TLockGuard<HAL::FPlatformMutex> ShutdownLock( ShutdownMutex );

    FThread Worker;
    {
        const HAL::TLockGuard<HAL::FPlatformMutex> Lock( QueueMutex );

        bIsAsync.store( false );
        Worker = std::move( WorkerThread );
    }

    if ( Worker.IsJoinable() )
    {
        static_cast<void>( Worker.RequestStop() );
        Worker.Join();
    }
}

/* */

FLogSinkRegistration FLogger::AddSink ( ILogSink &InSink ) noexcept
{
    /**
     * INFO: The exclusive lock would deadlock against the shared one held by the dispatch.
     */
    LUMEN_ASSERT( not bInSinkDispatch );

    const HAL::TLockGuard<HAL::FPlatformSharedMutex> Lock( SinkMutex );

    Sinks.push_back( &InSink );
    return FLogSinkRegistration( InSink );
}

/* */

void FLogger::RemoveSink ( ILogSink &InSink ) noexcept
{
    LUMEN_ASSERT( not bInSinkDispatch );

    const HAL::TLockGuard<HAL::FPlatformSharedMutex> Lock( SinkMutex );

    /**
     * NOTE: One entry only, so a sink registered twice keeps its other registration.
     */
    if ( const auto Found = Algo::FindOrNone( Sinks.begin(), Sinks.end(), &InSink ) )
    {
        Sinks.erase( *Found );
    }
}

/* */

void FLogger::DispatchToSinks ( const FLogMessage &InMessage ) noexcept
{
    if ( bInSinkDispatch )
    {
        return;
    }

    const HAL::TSharedLock<HAL::FPlatformSharedMutex> Lock( SinkMutex );

    bInSinkDispatch = true;
    Algo::ForEach( Sinks, [&InMessage] ( ILogSink *const InSink ) noexcept
    {
        InSink->Receive( InMessage );
    } );
    bInSinkDispatch = false;
}

/* */

void FLogger::Emit ( const FLogMessage &InMessage ) noexcept
{
    CoutMessage( InMessage );
    DispatchToSinks( InMessage );

    if ( InMessage.Verbosity == ELogVerbosity::Fatal )
    {
        std::fflush( stdout );
        HAL::FPlatformSignal::Raise( HAL::ESystemSignal::Terminate );
    }
}

/* */

void FLogger::EnqueueLogMessage ( const FLogCategory &Category, const ELogVerbosity::Type Verbosity, FString &&Message )
{
    FLogMessage LogMessage{
        .Category  = Category,
        .Verbosity = Verbosity,
        .Message   = std::move( Message ),
        .Timestamp = HAL::FPlatformTime::Seconds(),
    };

    /**
     * INFO: Never queued from a sink: the worker would feed the sink its own messages forever.
     */
    if ( bInSinkDispatch )
    {
        Emit( LogMessage );
        return;
    }

    if ( Verbosity == ELogVerbosity::Fatal )
    {
        Shutdown();
        Emit( LogMessage );
        return;
    }

    const Bool bQueued = [&] -> Bool
    {
        const HAL::TLockGuard<HAL::FPlatformMutex> Lock( QueueMutex );
        const Bool bAsync = bIsAsync.load();
        if ( bAsync ) [[likely]]
        {
            LogMessageQueue.push( std::move( LogMessage ) );
        }
        return bAsync;
    }();

    if ( bQueued )
    {
        Condition.NotifyOne();
        return;
    }

    Emit( LogMessage );
}

/* */

void FLogger::FlushLogMessages ( const FStopToken &InStopToken )
{
    decltype( LogMessageQueue ) Batch;
    const FStopCallback StopCallback( InStopToken, [this]
    {
        Condition.NotifyAll();
    } );

    for ( ;; )
    {
        {
            HAL::TUniqueLock<HAL::FPlatformMutex> Lock( QueueMutex );

            Condition.Wait( Lock, [this, &InStopToken]
            {
                return InStopToken.StopRequested() or not LogMessageQueue.empty();
            } );

            if ( LogMessageQueue.empty() )
            {
                return;
            }

            std::swap( Batch, LogMessageQueue );
        }

        while ( not Batch.empty() )
        {
            Emit( Batch.front() );
            Batch.pop();
        }

        std::fflush( stdout );
    }
}

/* */

/** NOLINTNEXTLINE (readability-convert-member-functions-to-static) */
void FLogger::CoutMessage ( const FLogMessage &LogMessage ) const noexcept
{
    static constexpr const AnsiChar *const ResetColor   = "\033[0m";
    static constexpr const AnsiChar *const FormatString = "[{:.4f}] {}: {}{}: {}{}";

    /**
     * NOTE: Runs once, needed on Windows consoles; trivially true elsewhere.
     */
    [[maybe_unused]] static const Bool bAnsiEscapeCodesReady = Internal::EnableAnsiEscapeCodes();

    const AnsiChar *const VerbosityColor = ColorForVerbosity( LogMessage.Verbosity );
    const FStringView VerbosityString    = Meta::EnumName( LogMessage.Verbosity );

    try
    {
        std::println( FormatString, LogMessage.Timestamp, LogMessage.Category.CategoryName, VerbosityColor, VerbosityString,
                      LogMessage.Message, ResetColor );
    }
    catch ( const std::exception &Exception )
    {
        Flush( "Log message output failed: " );
        Flush( Exception.what() );
        Flush( LUMEN_NEWLINE );
    }
}

} // namespace Lumen
