/**
 * @file ParserErrorTests.cpp
 * @brief Unit tests for parser error types and result helpers.
 */

#include <Parser/ParserError.hpp>
#include <Tests/UnitTest.hpp>

/**
 * Private
 */

namespace Lumen
{

namespace
{

    using namespace Parser;

    LUMEN_TEST( ParserError_ParseFailure, CarriesAllFields )
    {
        const auto Failure =
            MakeSyntaxError( FString( "bad token" ), FParserLocation{ .Line = 4U, .Column = 11U }, FString( "Window.Width" ) );
        const FParserError &Error = Failure.Error();

        LUMEN_CHECK_EQ( Error.Code, EParseErrorCode::SyntaxError );
        LUMEN_CHECK_EQ( Error.Message, "bad token" );
        LUMEN_CHECK_EQ( Error.Path, "Window.Width" );
        LUMEN_CHECK_EQ( Error.Location.Line, 4U );
        LUMEN_CHECK_EQ( Error.Location.Column, 11U );
        LUMEN_CHECK_TRUE( Error.Source.empty() );
    }

    LUMEN_TEST( ParserError_ParseFailure, DefaultsAreEmpty )
    {
        const auto Failure        = MakeIoFailure( FString( "cannot read" ) );
        const FParserError &Error = Failure.Error();

        LUMEN_CHECK_TRUE( Error.Path.empty() );
        LUMEN_CHECK_EQ( Error.Location.Line, 0U );
        LUMEN_CHECK_EQ( Error.Location.Column, 0U );
    }

    LUMEN_TEST( ParserError_Failed, DistinguishesSuccessFromFailure )
    {
        const TParseResult<Int32> Success = 42;
        const TParseResult<Int32> Failure = MakeOutOfRangeFailure( FString( "too big" ) );

        LUMEN_CHECK_FALSE( Failed( Success ) );
        LUMEN_CHECK_TRUE( Failed( Failure ) );
    }

    LUMEN_TEST( ParserError_ErrorOf, ReturnsTheHeldError )
    {
        const TParseResult<Int32> Failure = MakeDuplicateKeyFailure( FString( "dup" ) );

        LUMEN_CHECK_EQ( ErrorOf( Failure ).Code, EParseErrorCode::DuplicateKey );
    }

    LUMEN_TEST( ParserError_ForwardFailure, RewrapsErrorForAnotherResultType )
    {
        TParseResult<FString> Source =
            MakeTypeMismatchFailure( FString( "expected integer" ), FParserLocation{ 2U, 3U }, FString( "A.B" ) );
        const TParseResult<Int32> Forwarded = ForwardFailure( Source );

        LUMEN_CHECK_HAS_ERROR( Forwarded );
        LUMEN_CHECK_EQ( Forwarded.Error().Code, EParseErrorCode::TypeMismatch );
        LUMEN_CHECK_EQ( Forwarded.Error().Message, "expected integer" );
        LUMEN_CHECK_EQ( Forwarded.Error().Path, "A.B" );
        LUMEN_CHECK_EQ( Forwarded.Error().Location.Line, 2U );
        LUMEN_CHECK_EQ( Forwarded.Error().Location.Column, 3U );
    }

    LUMEN_TEST( ParserError_ToString, IsNoexcept )
    {
        static_assert( noexcept( FParserError{}.ToString() ) );
        LUMEN_CHECK_TRUE( true );
    }

    LUMEN_TEST( ParserError_ToString, OmitsAbsentParts )
    {
        const FParserError Error{
            .Code     = EParseErrorCode::SyntaxError,
            .Message  = "unexpected end",
            .Source   = {},
            .Path     = {},
            .Location = {},
        };
        const FString Text = Error.ToString();

        LUMEN_CHECK_TRUE( Text.find( "unexpected end" ) != FString::npos );
        LUMEN_CHECK_TRUE( Text.find( "(at '" ) == FString::npos );
        LUMEN_CHECK_TRUE( Text.find( "[line" ) == FString::npos );
    }

    LUMEN_TEST( ParserError_ToString, IncludesSourcePathAndLocation )
    {
        const FParserError Error{
            .Code     = EParseErrorCode::TypeMismatch,
            .Message  = "expected integer, got 'abc'",
            .Source   = "config.yaml",
            .Path     = "Window.PosX",
            .Location = FParserLocation{ 4U, 11U },
        };
        const FString Text = Error.ToString();

        LUMEN_CHECK_TRUE( Text.find( "config.yaml: " ) == 0 );
        LUMEN_CHECK_TRUE( Text.find( "expected integer, got 'abc'" ) != FString::npos );
        LUMEN_CHECK_TRUE( Text.find( "(at 'Window.PosX')" ) != FString::npos );
        LUMEN_CHECK_TRUE( Text.find( "[line 4, column 11]" ) != FString::npos );
#if LUMEN_HAS_REFLECTION
        LUMEN_CHECK_TRUE( Text.find( "TypeMismatch" ) != FString::npos );
#endif
    }

} // namespace

} // namespace Lumen
