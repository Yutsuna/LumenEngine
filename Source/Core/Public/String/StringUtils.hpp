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

namespace Lumen
{
/** @brief Checks if the given character is a space character. */
[[nodiscard]] constexpr CORE_EXPORT Bool IsSpace ( const AnsiChar InChar ) noexcept;

/** @brief Checks if the given null-terminated string contains only space characters. */
[[nodiscard]] constexpr CORE_EXPORT Bool IsSpace ( const AnsiChar *const InCString ) noexcept;

/** @brief Checks if the given character is an ASCII decimal digit. */
[[nodiscard]] constexpr CORE_EXPORT Bool IsDecimalDigit ( const AnsiChar InChar ) noexcept;

/** @brief Checks if the given string view contains only space characters. */
[[nodiscard]] constexpr CORE_EXPORT Bool IsSpace ( FStringView InStringView ) noexcept;

/** @brief To lower ASCII (Branchless-friendly single comparison) */
[[nodiscard]] constexpr CORE_EXPORT AnsiChar ToLower ( const AnsiChar InChar ) noexcept;

/** @brief Checks if the given character is an ASCII identifier character. */
[[nodiscard]] constexpr Bool IsAsciiIdentifierChar ( const AnsiChar InCharacter ) noexcept;

/** @brief Skips whitespace characters at the beginning of a string. */
[[nodiscard]] constexpr USize SkipWhitespace ( const FStringView InSource, USize InOffset ) noexcept;

/** @brief Skips whitespace characters at the beginning of a string. */
[[nodiscard]] constexpr USize SkipWhitespace ( FStringView InString ) noexcept;

/**
 * @brief Converts a StringView to a lower-case FString (Allocates).
 * Note: Handles both FString and FStringView via implicit conversion.
 */
[[nodiscard]] constexpr CORE_EXPORT FString ToLower ( FStringView InString );

/** @brief In-place conversion to lower-case (Zero allocations). */
constexpr CORE_EXPORT void ToLowerInline ( FString &InOutString ) noexcept;

/** @brief Case-insensitive comparison (Zero allocations, early exit). */
[[nodiscard]] constexpr CORE_EXPORT Bool EqualsIgnoreCase ( FStringView InStringA, FStringView InStringB ) noexcept;

/** @brief Converts an unsigned integer to its decimal FString, reusing AppendUInt64. */
[[nodiscard]] CORE_EXPORT FString ToString ( UInt64 InValue ) noexcept;

/** @brief Converts a signed integer to its decimal FString. */
[[nodiscard]] CORE_EXPORT FString ToString ( Int64 InValue ) noexcept;

/** @brief Strips leading spaces */
[[nodiscard]] constexpr CORE_EXPORT FStringView StripParam ( FStringView InArgument ) noexcept;

/** @brief Strips dashes ( - and -- ) */
[[nodiscard]] constexpr CORE_EXPORT FStringView StripDashes ( FStringView InArgument ) noexcept;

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
[[nodiscard]] constexpr CORE_EXPORT Bool AppendCString ( AnsiChar *const InOutBuffer,
                                                         USize &InOutOffset,
                                                         const USize InCapacity,
                                                         const AnsiChar *const InCString ) noexcept;

[[nodiscard]] CORE_EXPORT Bool AppendUInt64 ( AnsiChar *const InOutBuffer,
                                              USize &InOutOffset,
                                              const USize InCapacity,
                                              const UInt64 InValue ) noexcept;

} // namespace Lumen

#include "Inline/StringUtils.inl"
