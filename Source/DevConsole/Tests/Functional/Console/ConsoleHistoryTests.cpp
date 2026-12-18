/**
 * @file ConsoleHistoryTests.cpp
 * @brief Functional tests for the console history.
 */

#include <Console/ConsoleHistory.hpp>

#include <Filesystem/File.hpp>
#include <Filesystem/MemoryFileSystem.hpp>

#include <Tests/UnitTest.hpp>

namespace Lumen
{

LUMEN_TEST( FConsoleHistory_Add, KeepsOrderAndIgnoresBlankAndRepeatedLines )
{
    DevConsole::FConsoleHistory History( 8ULL );
    History.Add( "first" );
    History.Add( "   " );
    History.Add( "" );
    History.Add( "second" );
    History.Add( "second" );
    History.Add( "first" );

    const TSpan<const FString> Lines = History.GetLines();
    LUMEN_CHECK_EQ( Lines.size(), 3ULL );
    LUMEN_CHECK_EQ( Lines[0], "first" );
    LUMEN_CHECK_EQ( Lines[1], "second" );
    LUMEN_CHECK_EQ( Lines[2], "first" );
}

LUMEN_TEST( FConsoleHistory_Add, DropsTheOldestBeyondTheCapacity )
{
    DevConsole::FConsoleHistory History( 2ULL );
    History.Add( "a1" );
    History.Add( "b2" );
    History.Add( "c3" );

    const TSpan<const FString> Lines = History.GetLines();
    LUMEN_CHECK_EQ( Lines.size(), 2ULL );
    LUMEN_CHECK_EQ( Lines[0], "b2" );
    LUMEN_CHECK_EQ( Lines[1], "c3" );
}

LUMEN_TEST( FConsoleHistory_Add, ZeroCapacityKeepsNothing )
{
    DevConsole::FConsoleHistory History( 0ULL );
    History.Add( "ignored" );
    LUMEN_CHECK_TRUE( History.GetLines().empty() );
}

LUMEN_TEST( FConsoleHistory_File, RoundTripsThroughAFile )
{
    /**
     * INFO: The in-memory filesystem is read-only once opened, so the write goes through the real one,
     *       into a file removed at the end.
     */
    Filesystem::IFileSystem &FileSystem = Filesystem::GetDefaultFileSystem();
    const Filesystem::FPath File( "DevConsoleHistoryRoundTrip.tmp" );

    DevConsole::FConsoleHistory Written( 8ULL );
    Written.Add( "get RenderingConfig.MaxFrameRate" );
    Written.Add( "multi\nline" );
    Written.Add( "list Renderer" );
    LUMEN_CHECK_HAS_VALUE( Written.Save( FileSystem, File ) );

    DevConsole::FConsoleHistory Read( 8ULL );
    const auto Loaded = Read.Load( FileSystem, File );
    static_cast<void>( Filesystem::FFile::Delete( File ) );
    LUMEN_CHECK_HAS_VALUE( Loaded );
    LUMEN_CHECK_EQ( Read.GetLines().size(), 2ULL );
    LUMEN_CHECK_EQ( Read.GetLines()[0], "get RenderingConfig.MaxFrameRate" );
    LUMEN_CHECK_EQ( Read.GetLines()[1], "list Renderer" );
}

LUMEN_TEST( FConsoleHistory_File, LoadingHonorsTheCapacity )
{
    Filesystem::FMemoryFileSystem FileSystem;
    const Filesystem::FPath File( "console.history" );
    LUMEN_CHECK_HAS_VALUE( FileSystem.AddFile( "console.history", "one\ntwo\nthree\n" ) );

    DevConsole::FConsoleHistory History( 2ULL );
    LUMEN_CHECK_HAS_VALUE( History.Load( FileSystem, File ) );
    LUMEN_CHECK_EQ( History.GetLines().size(), 2ULL );
    LUMEN_CHECK_EQ( History.GetLines()[0], "two" );
    LUMEN_CHECK_EQ( History.GetLines()[1], "three" );
}

LUMEN_TEST( FConsoleHistory_File, AMissingFileIsAnEmptyHistory )
{
    Filesystem::FMemoryFileSystem FileSystem;
    DevConsole::FConsoleHistory History( 4ULL );
    LUMEN_CHECK_HAS_VALUE( History.Load( FileSystem, Filesystem::FPath( "never.written" ) ) );
    LUMEN_CHECK_TRUE( History.GetLines().empty() );
}

} // namespace Lumen
