/**
 * @file ParserCommandLineTests.cpp
 * @brief Unit tests for the command-line reader.
 */

#include <Parser/ParserCommandLine.hpp>
#include <Parser/ParserPath.hpp>
#include <Tests/UnitTest.hpp>

/**
 * Private
 */

namespace Lumen
{

namespace
{

    using namespace Parser;

    LUMEN_TEST( ParserCommandLine_Read, KeyValuePairsBecomeStringNodes )
    {
        const AnsiChar *Argv[] = { "app", "--Width=1920", "--Title=Lumen Engine" };
        const auto Doc         = ReadCommandLine( 3, Argv );
        LUMEN_CHECK_HAS_VALUE( Doc );

        LUMEN_CHECK_EQ( Doc->Kind, EValueKind::Object );
        LUMEN_CHECK_EQ( Doc->Find( "Width" )->Kind, EValueKind::String );
        LUMEN_CHECK_EQ( Doc->Find( "Width" )->Text, "1920" );
        LUMEN_CHECK_EQ( Doc->Find( "Title" )->Text, "Lumen Engine" );
    }

    LUMEN_TEST( ParserCommandLine_Read, DottedPathsNestObjects )
    {
        const AnsiChar *Argv[] = { "app", "--Window.Position.X=10", "--Window.Width=1280" };
        const auto Doc         = ReadCommandLine( 3, Argv );
        LUMEN_CHECK_HAS_VALUE( Doc );

        const FParserValue *Width    = FindPath( *Doc, "Window.Width" );
        const FParserValue *Position = FindPath( *Doc, "Window.Position.X" );
        LUMEN_CHECK_TRUE( Width != nullptr );
        LUMEN_CHECK_TRUE( Position != nullptr );
        LUMEN_CHECK_EQ( Width->Text, "1280" );
        LUMEN_CHECK_EQ( Position->Text, "10" );
    }

    LUMEN_TEST( ParserCommandLine_Read, BareFlagMeansTrue )
    {
        const AnsiChar *Argv[] = { "app", "--Fullscreen" };
        const auto Doc         = ReadCommandLine( 2, Argv );
        LUMEN_CHECK_HAS_VALUE( Doc );

        LUMEN_CHECK_EQ( Doc->Find( "Fullscreen" )->Kind, EValueKind::String );
        LUMEN_CHECK_EQ( Doc->Find( "Fullscreen" )->Text, "true" );
    }

    LUMEN_TEST( ParserCommandLine_Read, RepeatedOptionLastWins )
    {
        const AnsiChar *Argv[] = { "app", "--Width=1280", "--Width=1920" };
        const auto Doc         = ReadCommandLine( 3, Argv );
        LUMEN_CHECK_HAS_VALUE( Doc );

        LUMEN_CHECK_EQ( Doc->Find( "Width" )->Text, "1920" );
        LUMEN_CHECK_EQ( Doc->Keys.size(), 1U );
    }

    LUMEN_TEST( ParserCommandLine_Read, ProgramNameIsSkipped )
    {
        const AnsiChar *Argv[] = { "--NotAnOption=1" };
        const auto Doc         = ReadCommandLine( 1, Argv );
        LUMEN_CHECK_HAS_VALUE( Doc );

        LUMEN_CHECK_TRUE( Doc->Keys.empty() );
    }

    LUMEN_TEST( ParserCommandLine_Read, EmptyValueIsAllowed )
    {
        const AnsiChar *Argv[] = { "app", "--Title=" };
        const auto Doc         = ReadCommandLine( 2, Argv );
        LUMEN_CHECK_HAS_VALUE( Doc );

        LUMEN_CHECK_EQ( Doc->Find( "Title" )->Kind, EValueKind::String );
        LUMEN_CHECK_TRUE( Doc->Find( "Title" )->Text.empty() );
    }

    /**
     * Failures
     */

    LUMEN_TEST( ParserCommandLine_ReadErrors, ArgumentWithoutDashes )
    {
        const AnsiChar *Argv[] = { "app", "Width=1920" };
        const auto Result      = ReadCommandLine( 2, Argv );
        LUMEN_CHECK_HAS_ERROR( Result );
        LUMEN_CHECK_EQ( Result.Error().Code, EParseErrorCode::SyntaxError );
    }

    LUMEN_TEST( ParserCommandLine_ReadErrors, LoneDashes )
    {
        const AnsiChar *Argv[] = { "app", "--" };
        const auto Result      = ReadCommandLine( 2, Argv );
        LUMEN_CHECK_HAS_ERROR( Result );
        LUMEN_CHECK_EQ( Result.Error().Code, EParseErrorCode::SyntaxError );
    }

    LUMEN_TEST( ParserCommandLine_ReadErrors, EmptyOptionName )
    {
        const AnsiChar *Argv[] = { "app", "--=1" };
        const auto Result      = ReadCommandLine( 2, Argv );
        LUMEN_CHECK_HAS_ERROR( Result );
        LUMEN_CHECK_EQ( Result.Error().Code, EParseErrorCode::SyntaxError );
    }

    LUMEN_TEST( ParserCommandLine_ReadErrors, EmptyPathSegment )
    {
        const AnsiChar *Argv[] = { "app", "--Window..Width=1" };
        const auto Result      = ReadCommandLine( 2, Argv );
        LUMEN_CHECK_HAS_ERROR( Result );
        LUMEN_CHECK_EQ( Result.Error().Code, EParseErrorCode::SyntaxError );
    }

    LUMEN_TEST( ParserCommandLine_ReadErrors, CannotNestUnderScalar )
    {
        const AnsiChar *Argv[] = { "app", "--Window=1", "--Window.Width=2" };
        const auto Result      = ReadCommandLine( 3, Argv );
        LUMEN_CHECK_HAS_ERROR( Result );
        LUMEN_CHECK_EQ( Result.Error().Code, EParseErrorCode::TypeMismatch );
    }

} // namespace

} // namespace Lumen
