/**
 * @file LogSinkTests.cpp
 * @brief Functional tests for logger sinks and their RAII registration.
 */

#include <Logging/Logger.hpp>

#include <Tests/UnitTest.hpp>

#include <HAL/LockGuard.hpp>
#include <HAL/PlatformMutex.hpp>
#include <HAL/PlatformTime.hpp>

#include <Templates/Vector.hpp>
#include <Thread/Thread.hpp>

#include <utility>

namespace Lumen
{

namespace
{

    LUMEN_LOG_DEFINE_CATEGORY( LogSinkTest, "LogSinkTest" )

    /** @brief Forces synchronous logging for the scope, then restores the runner's asynchronous mode. */
    struct FSynchronousLogScope final
    {
        FSynchronousLogScope () noexcept
        {
            FLogger::GetInstance().Shutdown();
        }

        ~FSynchronousLogScope () noexcept
        {
            FLogger::GetInstance().Initialize();
        }
    };

    /** @brief Records the messages of the test category, optionally sharing an arrival journal. */
    class FRecordingSink final : public ILogSink
    {
    public:

        explicit FRecordingSink ( const Int32 InId = 0, TVector<Int32> *const InJournal = nullptr ) noexcept
            : Id( InId ), Journal( InJournal )
        {
            /** Empty */
        }

        void Receive ( const FLogMessage &InMessage ) noexcept override
        {
            if ( InMessage.Category.CategoryName != LogSinkTest.CategoryName )
            {
                return;
            }
            const HAL::TLockGuard<HAL::FPlatformMutex> Lock( Mutex );
            Messages.push_back( InMessage.Message );
            if ( Journal != nullptr )
            {
                Journal->push_back( Id );
            }
        }

        [[nodiscard]] TVector<FString> GetMessages () noexcept
        {
            const HAL::TLockGuard<HAL::FPlatformMutex> Lock( Mutex );
            return Messages;
        }

    private:

        HAL::FPlatformMutex Mutex;
        TVector<FString> Messages;
        Int32 Id;
        TVector<Int32> *Journal;
    };

    /** @brief Stays inside Receive long enough for a concurrent removal to overlap it. */
    class FSlowSink final : public ILogSink
    {
    public:

        void Receive ( const FLogMessage &InMessage ) noexcept override
        {
            if ( InMessage.Category.CategoryName != LogSinkTest.CategoryName )
            {
                return;
            }
            bEntered.store( true );
            HAL::FPlatformTime::Sleep( 0.05 );
            bFinished.store( true );
        }

        TAtomic<Bool> bEntered{ false };
        TAtomic<Bool> bFinished{ false };
    };

    /** @brief Logs from inside Receive. */
    class FChattySink final : public ILogSink
    {
    public:

        void Receive ( const FLogMessage &InMessage ) noexcept override
        {
            if ( InMessage.Category.CategoryName != LogSinkTest.CategoryName )
            {
                return;
            }
            ReceiveCount.fetch_add( 1 );
            LUMEN_LOG_INFO( LogSinkTest, "nested" );
        }

        TAtomic<Int32> ReceiveCount{ 0 };
    };

    LUMEN_TEST( CoreLogSink, SynchronousModeReachesSinksInRegistrationOrder )
    {
        const FSynchronousLogScope Synchronous;

        TVector<Int32> Journal;
        FRecordingSink First( 1, &Journal );
        FRecordingSink Second( 2, &Journal );
        const FLogSinkRegistration FirstRegistration  = FLogger::GetInstance().AddSink( First );
        const FLogSinkRegistration SecondRegistration = FLogger::GetInstance().AddSink( Second );

        LUMEN_LOG_INFO( LogSinkTest, "value {}", 42 );

        LUMEN_CHECK_TRUE( First.GetMessages() == TVector<FString>{ "value 42" } );
        LUMEN_CHECK_TRUE( Second.GetMessages() == TVector<FString>{ "value 42" } );
        LUMEN_CHECK_TRUE( ( Journal == TVector<Int32>{ 1, 2 } ) );
    }

    LUMEN_TEST( CoreLogSink, AsynchronousModeDeliversQueuedMessagesInOrder )
    {
        FRecordingSink Sink;
        const FLogSinkRegistration Registration = FLogger::GetInstance().AddSink( Sink );

        LUMEN_LOG_INFO( LogSinkTest, "first" );
        LUMEN_LOG_INFO( LogSinkTest, "second" );

        /** NOTE: Shutdown drains the queue; restore the runner's asynchronous mode right after. */
        FLogger::GetInstance().Shutdown();
        FLogger::GetInstance().Initialize();

        LUMEN_CHECK_TRUE( ( Sink.GetMessages() == TVector<FString>{ "first", "second" } ) );
    }

    LUMEN_TEST( CoreLogSink, ReleasingTheRegistrationStopsDelivery )
    {
        const FSynchronousLogScope Synchronous;

        FRecordingSink Sink;
        FLogSinkRegistration Registration = FLogger::GetInstance().AddSink( Sink );
        LUMEN_LOG_INFO( LogSinkTest, "kept" );
        Registration.Reset();
        Registration.Reset();
        LUMEN_LOG_INFO( LogSinkTest, "dropped" );

        LUMEN_CHECK_TRUE( Sink.GetMessages() == TVector<FString>{ "kept" } );
    }

    LUMEN_TEST( CoreLogSink, MoveTransfersTheRegistration )
    {
        const FSynchronousLogScope Synchronous;

        FRecordingSink Replaced;
        FRecordingSink Sink;
        FLogSinkRegistration Target = FLogger::GetInstance().AddSink( Replaced );
        {
            FLogSinkRegistration Source = FLogger::GetInstance().AddSink( Sink );
            FLogSinkRegistration Moved( std::move( Source ) );
            Target = std::move( Moved );
        }
        LUMEN_LOG_INFO( LogSinkTest, "after move" );

        LUMEN_CHECK_TRUE( Replaced.GetMessages().empty() );
        LUMEN_CHECK_TRUE( Sink.GetMessages() == TVector<FString>{ "after move" } );
    }

    LUMEN_TEST( CoreLogSink, ReleaseWaitsForARunningReceive )
    {
        FSlowSink Sink;
        FLogSinkRegistration Registration = FLogger::GetInstance().AddSink( Sink );

        LUMEN_LOG_INFO( LogSinkTest, "slow" );
        while ( not Sink.bEntered.load() )
        {
            FThread::Yield();
        }
        Registration.Reset();

        LUMEN_CHECK_TRUE( Sink.bFinished.load() );
    }

    LUMEN_TEST( CoreLogSink, MessagesLoggedBySinksDoNotReenterSinks )
    {
        FChattySink Sink;
        const FLogSinkRegistration Registration = FLogger::GetInstance().AddSink( Sink );

        LUMEN_LOG_INFO( LogSinkTest, "asynchronous" );
        FLogger::GetInstance().Shutdown();
        LUMEN_CHECK_EQ( Sink.ReceiveCount.load(), 1 );

        LUMEN_LOG_INFO( LogSinkTest, "synchronous" );
        LUMEN_CHECK_EQ( Sink.ReceiveCount.load(), 2 );

        FLogger::GetInstance().Initialize();
    }

    LUMEN_TEST( CoreLogSink, ConcurrentRegistrationWhileLogging )
    {
        constexpr Int32 ThreadCount    = 4;
        constexpr Int32 IterationCount = 50;

        FRecordingSink Permanent;
        const FLogSinkRegistration Registration = FLogger::GetInstance().AddSink( Permanent );
        {
            TVector<FThread> Threads;
            for ( Int32 ThreadIndex = 0; ThreadIndex < ThreadCount; ++ThreadIndex )
            {
                Threads.emplace_back( [] ( const FStopToken & ) noexcept
                {
                    for ( Int32 Iteration = 0; Iteration < IterationCount; ++Iteration )
                    {
                        FRecordingSink Transient;
                        const FLogSinkRegistration Temporary = FLogger::GetInstance().AddSink( Transient );
                        LUMEN_LOG_VERY_VERBOSE( LogSinkTest, "churn" );
                    }
                } );
            }
        }
        FLogger::GetInstance().Shutdown();
        FLogger::GetInstance().Initialize();

        LUMEN_CHECK_EQ( Permanent.GetMessages().size(), static_cast<USize>( ThreadCount * IterationCount ) );
    }

} // namespace

} // namespace Lumen
