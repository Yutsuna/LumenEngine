/**
 * @file ConsoleLogSinkTests.cpp
 * @brief Functional tests for the log sink feeding the console.
 */

#include <Console/ConsoleLogSink.hpp>

#include <String/StringUtils.hpp>
#include <Tests/UnitTest.hpp>

namespace Lumen
{

namespace
{

    [[nodiscard]] FLogMessage MakeMessage ( FString InText, const ELogVerbosity::Type InVerbosity = ELogVerbosity::Display )
    {
        return FLogMessage{
            .Category = FLogCategory( "LogTest" ), .Verbosity = InVerbosity, .Message = std::move( InText ), .Timestamp = 1.5 };
    }

} // namespace

LUMEN_TEST( FConsoleLogSink_Receive, FormatsTimestampCategoryVerbosityAndText )
{
    DevConsole::FConsoleLogSink Sink;
    LUMEN_CHECK_TRUE( Sink.Initialize( 4ULL ) );
    Sink.Receive( MakeMessage( "hello", ELogVerbosity::Warning ) );

    const TOptional<DevConsole::FConsoleLogLine> Line = Sink.Pop();
    LUMEN_CHECK_TRUE( Line.HasValue() );
    LUMEN_CHECK_EQ( Line->GetText(), "[1.5000] LogTest: Warning: hello" );
    LUMEN_CHECK_FALSE( Sink.Pop().HasValue() );
}

LUMEN_TEST( FConsoleLogSink_Receive, KeepsArrivalOrder )
{
    DevConsole::FConsoleLogSink Sink;
    LUMEN_CHECK_TRUE( Sink.Initialize( 8ULL ) );
    for ( const FStringView Text : { FStringView( "one" ), FStringView( "two" ), FStringView( "three" ) } )
    {
        Sink.Receive( MakeMessage( FString( Text ) ) );
    }

    for ( const FStringView Expected : { FStringView( "one" ), FStringView( "two" ), FStringView( "three" ) } )
    {
        const TOptional<DevConsole::FConsoleLogLine> Line = Sink.Pop();
        LUMEN_CHECK_TRUE( Line.HasValue() );
        LUMEN_CHECK_TRUE( Line->GetText().ends_with( Expected ) );
    }
}

LUMEN_TEST( FConsoleLogSink_Receive, CountsTheMessagesAFullQueueDrops )
{
    DevConsole::FConsoleLogSink Sink;
    LUMEN_CHECK_TRUE( Sink.Initialize( 2ULL ) );
    for ( Int32 Count = 0; Count < 10; ++Count )
    {
        Sink.Receive( MakeMessage( "line" ) );
    }

    UInt32 Kept = 0U;
    while ( Sink.Pop().HasValue() )
    {
        ++Kept;
    }
    const UInt64 Dropped = Sink.TakeDroppedCount();
    LUMEN_CHECK_EQ( static_cast<UInt64>( Kept ) + Dropped, 10ULL );
    LUMEN_CHECK_TRUE( Dropped > 0ULL );
    LUMEN_CHECK_EQ( Sink.TakeDroppedCount(), 0ULL );
}

LUMEN_TEST( FConsoleLogSink_Receive, TruncatesOnAUTF8Boundary )
{
    DevConsole::FConsoleLogSink Sink;
    LUMEN_CHECK_TRUE( Sink.Initialize( 2ULL ) );

    /** NOTE: Three-byte characters, so the cut at the capacity always lands inside one for some prefix length. */
    for ( USize Prefix = 0ULL; Prefix < 3ULL; ++Prefix )
    {
        FString Text( Prefix + 600ULL, 'a' );
        for ( Int32 Count = 0; Count < 200; ++Count )
        {
            Text += "\xE2\x82\xAC";
        }
        Sink.Receive( MakeMessage( Text ) );

        const TOptional<DevConsole::FConsoleLogLine> Line = Sink.Pop();
        LUMEN_CHECK_TRUE( Line.HasValue() );
        LUMEN_CHECK_TRUE( Line->GetText().size() <= DevConsole::FConsoleLogLine::Capacity );

        const FStringView Shown = Line->GetText();
        USize Offset            = 0ULL;
        while ( Offset < Shown.size() )
        {
            LUMEN_CHECK_TRUE( DecodeUTF8( Shown, Offset ).HasValue() );
        }
    }
}

LUMEN_TEST( FConsoleLogSink_Initialize, RefusesAZeroCapacity )
{
    DevConsole::FConsoleLogSink Sink;
    LUMEN_CHECK_FALSE( Sink.Initialize( 0ULL ) );
}

} // namespace Lumen
