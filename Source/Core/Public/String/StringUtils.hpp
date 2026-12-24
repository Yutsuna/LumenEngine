/**
 * @file StringUtils.hpp
 * @brief String utilities functions.
 */

#pragma once

#include <Core/CoreTypes.hpp>
#include <CoreExport.hpp>

#include <Algo/Any.hpp>
#include <Algo/Equal.hpp>
#include <Algo/ForEach.hpp>

#include <String/String.hpp>
#include <String/StringView.hpp>

#include <Templates/Invoke.hpp>
#include <Templates/Optional.hpp>

namespace Lumen
{

/** @brief Unicode replacement character U+FFFD substituted for undecodable input. */
inline constexpr UInt32 ReplacementPoint = 0xFFFDU;

/** @brief Checks if the given character is a space character. */
[[nodiscard]] constexpr Bool IsSpace ( const AnsiChar InChar ) noexcept;

/** @brief Checks if the given null-terminated string contains only space characters. */
[[nodiscard]] constexpr Bool IsSpace ( const AnsiChar *const InCString ) noexcept;

/** @brief Strips the BOM (Byte Order Mark) from the given string view. */
[[nodiscard]] constexpr FStringView StripBOM ( FStringView InString ) noexcept;

/** @brief Checks if the given character is a blank character (space or tab). */
[[nodiscard]] constexpr Bool IsBlank ( const AnsiChar InChar ) noexcept;

/** @brief Checks if the given character is an ASCII decimal digit. */
[[nodiscard]] constexpr Bool IsDecimalDigit ( const AnsiChar InChar ) noexcept;

/** @brief Checks if the given string view contains only space characters. */
[[nodiscard]] constexpr Bool IsSpace ( FStringView InStringView ) noexcept;

/** @brief To lower ASCII (Branchless-friendly single comparison) */
[[nodiscard]] constexpr AnsiChar ToLower ( const AnsiChar InChar ) noexcept;

/** @brief Checks if the given character is an ASCII alpha character. */
[[nodiscard]] constexpr Bool IsAlpha ( const AnsiChar InChar ) noexcept;

/** @brief Checks if the given character is an ASCII alpha-numeric character. */
[[nodiscard]] constexpr Bool IsAlphaNumeric ( const AnsiChar InChar ) noexcept;

/** @brief Checks if the given character is an ASCII identifier character. */
[[nodiscard]] constexpr Bool IsAsciiIdentifierChar ( const AnsiChar InCharacter ) noexcept;

/**
 * @brief Checks if a name is made of ASCII letters, digits, '_' and '-', and does not start with '-'.
 * @details Safe as a file name, as one segment of a dotted path and as a command line value.
 */
[[nodiscard]] constexpr Bool IsPlainName ( FStringView InName ) noexcept;

/** @brief Skips whitespace characters at the beginning of a string. */
[[nodiscard]] constexpr USize SkipWhitespace ( const FStringView InSource, USize InOffset ) noexcept;

/** @brief Skips whitespace characters at the beginning of a string. */
[[nodiscard]] constexpr USize SkipWhitespace ( FStringView InString ) noexcept;

/** @brief Trims blank characters (space or tab) from both ends of a string view. */
[[nodiscard]] constexpr FStringView TrimBlanks ( FStringView InString ) noexcept;

/**
 * @brief Converts a StringView to a lower-case FString.
 * Note: Handles both FString and FStringView via implicit conversion.
 */
[[nodiscard]] constexpr FString ToLower ( FStringView InString );

/** @brief In-place conversion to lower-case. */
constexpr void ToLowerInline ( FString &InOutString ) noexcept;

/** @brief Case-insensitive comparison. */
[[nodiscard]] constexpr Bool EqualsIgnoreCase ( FStringView InStringA, FStringView InStringB ) noexcept;

/** @brief Whether InText begins with InPrefix, ignoring case; an empty prefix begins every text. */
[[nodiscard]] constexpr Bool StartsWithIgnoreCase ( FStringView InText, FStringView InPrefix ) noexcept;

/** @brief Converts an unsigned integer to its decimal FString, reusing AppendUInt64. */
[[nodiscard]] CORE_EXPORT FString ToString ( UInt64 InValue ) noexcept;

/** @brief Converts a signed integer to its decimal FString. */
[[nodiscard]] CORE_EXPORT FString ToString ( Int64 InValue ) noexcept;

/** @brief Full-token std::from_chars; true only on an exact, error-free parse. */
template <typename TValue> [[nodiscard]] Bool TryParseNumber ( FStringView InToken, TValue &OutValue ) noexcept;

/** @brief Full-token std::from_chars in the given base (integers only). */
template <typename TValue> [[nodiscard]] Bool TryParseNumber ( FStringView InToken, TValue &OutValue, Int32 InBase ) noexcept;

/** @brief Strips leading spaces */
[[nodiscard]] constexpr FStringView StripParam ( FStringView InArgument ) noexcept;

/** @brief Strips dashes ( - and -- ) */
[[nodiscard]] constexpr FStringView StripDashes ( FStringView InArgument ) noexcept;

/** @brief Converts a raw C-string to an option string view (Strips leading dashes). */
[[nodiscard]] constexpr FStringView AsOption ( const AnsiChar *const InRawCString ) noexcept;

/**
 * @brief Appends a C-string to the output buffer.
 *
 * @param InOutBuffer The output buffer to append to.
 * @param InOutOffset The current offset in the output buffer.
 * @param InCapacity The capacity of the output buffer.
 * @param InCString The C-string to append.
 * @return True if the C-string was successfully appended, false otherwise.
 */
[[nodiscard]] constexpr Bool AppendCString ( AnsiChar *const InOutBuffer,
                                             USize &InOutOffset,
                                             const USize InCapacity,
                                             const AnsiChar *const InCString ) noexcept;

[[nodiscard]] CORE_EXPORT Bool AppendUInt64 ( AnsiChar *const InOutBuffer,
                                              USize &InOutOffset,
                                              const USize InCapacity,
                                              const UInt64 InValue ) noexcept;

/** @brief Appends a Unicode code point to the output string encoded as UTF-8. */
void AppendUTF8 ( FString &InOut, UInt32 InCodePoint );

/**
 * @brief Decodes the UTF-8 scalar value starting at InOutOffset and advances past it.
 * @param InText The UTF-8 encoded text.
 * @param InOutOffset The byte offset of the sequence to decode; untouched when already at or past the end of InText.
 * @return The code point; empty at the end of InText, or on malformed, overlong, surrogate, out-of-range or truncated
 *         input, in which case InOutOffset advances by exactly one byte so a decoding loop always progresses.
 */
[[nodiscard]] CORE_EXPORT TOptional<UInt32> DecodeUTF8 ( FStringView InText, USize &InOutOffset ) noexcept;

/**
 * @brief Matches InText against a glob pattern, case-sensitively and over the whole text.
 * @param InPattern `*` matches any run of characters (possibly empty), `?` exactly one; anything else matches itself.
 * @param InText The text to test.
 * @return True when the pattern covers all of InText.
 */
[[nodiscard]] CORE_EXPORT Bool MatchesWildcard ( FStringView InPattern, FStringView InText ) noexcept;

/**
 * @brief Copies InText with every non-overlapping occurrence of InPattern replaced by InReplacement.
 * @details Scans left to right and never rescans the replacement. An empty pattern replaces nothing.
 */
[[nodiscard]] CORE_EXPORT FString ReplaceAll ( FStringView InText, FStringView InPattern, FStringView InReplacement );

/** @brief Checks if the value is a UTF-16 high (leading) surrogate. */
[[nodiscard]] constexpr Bool IsHighSurrogate ( UInt32 InCodeUnit ) noexcept;

/** @brief Checks if the value is a UTF-16 low (trailing) surrogate. */
[[nodiscard]] constexpr Bool IsLowSurrogate ( UInt32 InCodeUnit ) noexcept;

/** @brief Combines a high and a low surrogate, both already checked, into their supplementary code point. */
[[nodiscard]] constexpr UInt32 CombineSurrogates ( UInt32 InHighSurrogate, UInt32 InLowSurrogate ) noexcept;

/** @brief Checks if the code point is a C0 or C1 control character, DEL included. */
[[nodiscard]] constexpr Bool IsControlCodePoint ( UInt32 InCodePoint ) noexcept;

/**
 * @brief Decodes a UTF-16 stream delivered one code unit at a time.
 * @param InCodeUnit The next code unit.
 * @param InOutHighSurrogate The high surrogate still awaiting its pair, zero when none; owned by the caller.
 * @return The completed code point; empty while a pair is incomplete or for a lone low surrogate. A high surrogate
 *         not followed by a low one is dropped.
 */
[[nodiscard]] CORE_EXPORT TOptional<UInt32> DecodeUTF16 ( UInt16 InCodeUnit, UInt16 &InOutHighSurrogate ) noexcept;

/** @brief Appends "true" or "false" to the output string. */
void AppendBool ( FString &InOut, Bool bInValue );

/** @brief Appends a signed integer described by its magnitude and sign to the output string. */
void AppendSignedInteger ( FString &InOut, UInt64 InMagnitude, Bool bInNegative );

/** @brief Appends InText as a JSON-style double-quoted string with escapes. */
void AppendJsonQuotedString ( FString &InOut, FStringView InText );

/** @brief Appends a floating-point value, writing NaN/Inf as the requested text tokens. */
void AppendFloatKindPreserving ( FString &InOut, Float64 InValue, FStringView InNanText, FStringView InInfText );

/** @brief Appends InItem to a list, preceded by InSeparator unless the list is still empty. */
void AppendSeparated ( FString &InOutList, FStringView InItem, FStringView InSeparator );

/**
 * @brief Joins the items of a range: `A, B, C`.
 * @param InItems The range; empty gives an empty text.
 * @param InSeparator What stands between two items.
 * @param InProjection Gives the text of one item, when the items are not texts themselves.
 */
template <typename TRange, typename TProjection>
[[nodiscard]] FString JoinStrings ( const TRange &InItems, FStringView InSeparator, TProjection &&InProjection );

template <typename TRange> [[nodiscard]] FString JoinStrings ( const TRange &InItems, FStringView InSeparator );

/**
 * @brief Appends one line to InOut, preceded by a single '\n' separator when InOut is not empty.
 * @details No trailing '\n' is written: consecutive lines stay joined without a final newline.
 */
void AppendLine ( FString &InOut, FStringView InLine );

} // namespace Lumen

#include "Inline/StringUtils.inl"
