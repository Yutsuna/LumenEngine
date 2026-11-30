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
[[nodiscard]] constexpr CORE_EXPORT Bool IsSpace ( const AnsiChar InChar ) noexcept
{
    return InChar == ' ' or static_cast<UInt32>( InChar - '\t' ) < 5U;
}

/** @brief Checks if the given null-terminated string contains only space characters. */
[[nodiscard]] constexpr CORE_EXPORT Bool IsSpace ( const AnsiChar *const InCString ) noexcept
{
    if ( InCString == nullptr ) [[unlikely]]
    {
        return false;
    }

    for ( const AnsiChar *Ptr = InCString; *Ptr != '\0'; ++Ptr )
    {
        if ( not IsSpace( *Ptr ) )
        {
            return false;
        }
    }
    return true;
}

/** @brief Checks if the given character is an ASCII decimal digit. */
[[nodiscard]] constexpr CORE_EXPORT Bool IsDecimalDigit ( const AnsiChar InChar ) noexcept
{
    return InChar >= '0' and InChar <= '9';
}

/** @brief Checks if the given string view contains only space characters. */
[[nodiscard]] constexpr CORE_EXPORT Bool IsSpace ( FStringView InStringView ) noexcept
{
    return not Algo::AnyOf( InStringView, [] ( AnsiChar Char ) noexcept
    {
        return not IsSpace( Char );
    } );
}

/** @brief To lower ASCII (Branchless-friendly single comparison) */
[[nodiscard]] constexpr CORE_EXPORT AnsiChar ToLower ( const AnsiChar InChar ) noexcept
{
    const auto U = static_cast<UInt8>( InChar );
    return ( static_cast<UInt8>( U - 'A' ) < 26U ) ? static_cast<AnsiChar>( U | 0x20 ) : InChar; /** NOLINT */
}

/** @brief Checks if the given character is an ASCII identifier character. */
[[nodiscard]] constexpr Bool IsAsciiIdentifierChar ( const AnsiChar InCharacter ) noexcept
{
    return ( InCharacter >= 'a' and InCharacter <= 'z' ) or ( InCharacter >= 'A' and InCharacter <= 'Z' ) or
           ( InCharacter == '_' );
}

/** @brief Skips whitespace characters at the beginning of a string. */
[[nodiscard]] constexpr USize SkipWhitespace ( const FStringView InSource, USize InOffset ) noexcept
{
    while ( InOffset < InSource.size() and IsSpace( InSource[InOffset] ) )
    {
        ++InOffset;
    }
    return InOffset;
}

/** @brief Skips whitespace characters at the beginning of a string. */
[[nodiscard]] constexpr USize SkipWhitespace ( FStringView InString ) noexcept
{
    return SkipWhitespace( InString, 0 );
}

/**
 * @brief Converts a StringView to a lower-case FString (Allocates).
 * Note: Handles both FString and FStringView via implicit conversion.
 */
[[nodiscard]] constexpr CORE_EXPORT FString ToLower ( FStringView InString )
{
    FString Result;
    Result.resize( InString.length() );

    FString::iterator WriteIt = Result.begin();
    Algo::ForEach( InString, [&WriteIt] ( const AnsiChar Char ) noexcept
    {
        *WriteIt = ToLower( Char );
        ++WriteIt;
    } );

    return Result;
}

/** @brief In-place conversion to lower-case (Zero allocations). */
constexpr CORE_EXPORT void ToLowerInline ( FString &InOutString ) noexcept
{
    Algo::ForEach( InOutString, [] ( AnsiChar &Char ) noexcept
    {
        Char = ToLower( Char );
    } );
}

/** @brief Case-insensitive comparison (Zero allocations, early exit). */
[[nodiscard]] constexpr CORE_EXPORT Bool EqualsIgnoreCase ( FStringView InStringA, FStringView InStringB ) noexcept
{
    if ( InStringA.length() != InStringB.length() )
    {
        return false;
    }

    return Algo::Equal( InStringA, InStringB, [] ( const AnsiChar A, const AnsiChar B ) noexcept -> Bool
    {
        return ToLower( A ) == ToLower( B );
    } );
}

/** @brief Converts an unsigned integer to its decimal FString, reusing AppendUInt64. */
[[nodiscard]] CORE_EXPORT FString ToString ( UInt64 InValue ) noexcept;

/** @brief Converts a signed integer to its decimal FString. */
[[nodiscard]] CORE_EXPORT FString ToString ( Int64 InValue ) noexcept;

/** @brief Strips leading spaces */
[[nodiscard]] constexpr CORE_EXPORT FStringView StripParam ( FStringView InArgument ) noexcept
{
    while ( not InArgument.empty() and InArgument.front() == ' ' )
    {
        InArgument.remove_prefix( 1 );
    }
    return InArgument;
}

/** @brief Strips dashes ( - and -- ) */
[[nodiscard]] constexpr CORE_EXPORT FStringView StripDashes ( FStringView InArgument ) noexcept
{
    if ( InArgument.starts_with( "--" ) )
    {
        InArgument.remove_prefix( 2 );
        return InArgument;
    }

    if ( InArgument.starts_with( '-' ) )
    {
        InArgument.remove_prefix( 1 );
        return InArgument;
    }

    return {};
}

/** @brief Converts a raw C-string to an option string view (Strips leading dashes). */
[[nodiscard]] constexpr FStringView AsOption ( const AnsiChar *const InRawCString ) noexcept
{
    if ( InRawCString == nullptr or InRawCString[0] != '-' )
    {
        return {};
    }
    return StripDashes( FStringView( InRawCString ) );
}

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
                                                         const AnsiChar *const InCString ) noexcept
{
    if ( InOutBuffer == nullptr or InCString == nullptr or InCapacity == 0 )
    {
        return false;
    }

    for ( const AnsiChar *Ptr = InCString; *Ptr != '\0'; ++Ptr )
    {
        if ( InOutOffset + 1 >= InCapacity )
        {
            return false;
        }
        InOutBuffer[InOutOffset++] = *Ptr;
    }

    InOutBuffer[InOutOffset] = '\0';
    return true;
}

/**
 * @brief Appends a 64-bit unsigned integer to the output buffer.
 *
 * @param InOutBuffer The output buffer to append to.
 * @param InOutOffset The current offset in the output buffer.
 * @param InCapacity The capacity of the output buffer.
 * @param InValue The 64-bit unsigned integer to append.
 * @return True if the integer was successfully appended, false otherwise.
 */
[[nodiscard]] CORE_EXPORT inline Bool
AppendUInt64 ( AnsiChar *const InOutBuffer, USize &InOutOffset, const USize InCapacity, const UInt64 InValue ) noexcept
{
    if ( InOutBuffer == nullptr or InCapacity == 0 or InOutOffset >= InCapacity - 1 )
    {
        return false;
    }

    const auto Converted = std::to_chars( InOutBuffer + InOutOffset, InOutBuffer + InCapacity - 1, InValue );
    if ( Converted.ec != std::errc{} )
    {
        return false;
    }

    InOutOffset              = static_cast<USize>( Converted.ptr - InOutBuffer );
    InOutBuffer[InOutOffset] = '\0';
    return true;
}

} // namespace Lumen
