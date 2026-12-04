/**
 * @file ParserScanner.hpp
 * @brief Shared text cursor for format readers: line/column tracking, JSON-style escapes.
 */

#pragma once

#include <Core/CoreTypes.hpp>

#include <Parser/ParserError.hpp>
#include <Parser/ParserValue.hpp>

#include <String/String.hpp>
#include <String/StringUtils.hpp>
#include <String/StringView.hpp>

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
        class FParserScanner
        {
        public:

            explicit FParserScanner ( const FStringView InText, const USize InStartLine = 1 ) noexcept;

        public:

            AnsiChar Take () noexcept;

            Bool Eat ( const AnsiChar InCharacter ) noexcept;
            Bool Eat ( const FStringView InWord ) noexcept;

            void SkipSpaces () noexcept;
            void SkipInlineSpaces () noexcept;

        public:

            [[nodiscard]] Bool AtEnd () const noexcept;
            [[nodiscard]] AnsiChar Peek ( const USize Ahead = 0 ) const noexcept;
            [[nodiscard]] FStringView Rest () const noexcept;
            [[nodiscard]] FStringView Since ( const USize InStart ) const noexcept;
            [[nodiscard]] USize GetPos () const noexcept;
            [[nodiscard]] FParserLocation Loc () const noexcept;
            [[nodiscard]] TUnexpected<FParserError> Fail ( const EParseErrorCode InCode, const FStringView InMessage ) const;

        private:

            FStringView Text;
            USize Pos       = 0;
            USize CurLine   = 1;
            USize CurColumn = 1;
        };

        Bool StripSign ( FStringView &InOutToken );
        FParserValue MakeSignedInteger ( const UInt64 InMagnitude, const Bool bInNegative, const FParserLocation InLocation );
        FParserValue *
        FindOrCreateObjectMember ( FParserValue &InNode, const FStringView InKey, const FParserLocation InLocation );

        void AppendUTF8 ( FString &Out, const UInt32 InCodePoint );

        TParseResult<UInt32> ReadHex4 ( FParserScanner &InScanner );
        TParseResult<FString> ReadQuotedString ( FParserScanner &InScanner, const AnsiChar InQuote );

        void WriteQuotedString ( FString &Out, const FStringView InText );
        void WriteBool ( FString &Out, const Bool bInValue );
        void WriteInteger ( FString &Out, const UInt64 InMagnitude, const Bool bInNegative );
        void WriteFloatKindPreserving ( FString &Out,
                                        const Float64 InValue,
                                        const FStringView InNanText,
                                        const FStringView InInfText );

    } // namespace Internal

} // namespace Parser

} // namespace Lumen
