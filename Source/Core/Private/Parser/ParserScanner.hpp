/**
 * @file ParserScanner.hpp
 * @brief Shared text cursor for format readers: line/column tracking and parser-specific helpers.
 */

#pragma once

#include <Core/CoreTypes.hpp>

#include <Parser/ParserError.hpp>
#include <Parser/ParserValue.hpp>

#include <String/String.hpp>
#include <String/StringView.hpp>
#include <String/TextScanner.hpp>

namespace Lumen
{

namespace Parser
{

    namespace Internal
    {

        constexpr USize MaxDepth = 128;

        /**
         * @class FParserScanner
         * @brief Scans a string for tokens, tracking line/column position.
         */
        class FParserScanner final : public FTextScanner
        {
        public:

            using FTextScanner::FTextScanner;

            [[nodiscard]] FParserLocation Loc () const noexcept
            {
                return FParserLocation{ .Line = static_cast<UInt32>( GetLine() ), .Column = static_cast<UInt32>( GetColumn() ) };
            }

            [[nodiscard]] TUnexpected<FParserError> Fail ( const EParseErrorCode InCode, const FStringView InMessage ) const
            {
                return ParseFailure( InCode, FString( InMessage ), Loc() );
            }
        };

        Bool StripSign ( FStringView &InOutToken );
        FParserValue MakeSignedInteger ( const UInt64 InMagnitude, const Bool bInNegative, const FParserLocation InLocation );
        FParserValue *
        FindOrCreateObjectMember ( FParserValue &InNode, const FStringView InKey, const FParserLocation InLocation );

        TParseResult<UInt32> ReadHex4 ( FParserScanner &InScanner );
        TParseResult<FString> ReadQuotedString ( FParserScanner &InScanner, const AnsiChar InQuote );

    } // namespace Internal

} // namespace Parser

} // namespace Lumen
