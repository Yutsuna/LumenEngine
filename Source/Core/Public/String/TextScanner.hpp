/**
 * @file TextScanner.hpp
 * @brief Generic text cursor, line scanning and C-style source cleanup utilities.
 */

#pragma once

#include <Core/CoreTypes.hpp>
#include <CoreExport.hpp>

#include <Concepts/Numeric.hpp>
#include <String/String.hpp>
#include <String/StringView.hpp>
#include <Templates/Optional.hpp>

namespace Lumen
{

/**
 * @struct FTextLine
 * @brief One line returned by FTextScanner, excluding its newline terminator.
 */
struct FTextLine final
{
    FStringView Text;
    UInt32 Line  = 1U;
    USize Offset = 0U;
};

/**
 * @class FTextScanner
 * @brief Non-owning text cursor with line and column tracking.
 */
class FTextScanner
{
public:

    explicit constexpr FTextScanner ( FStringView InText, USize InStartLine = 1U ) noexcept;

    constexpr AnsiChar Take () noexcept;
    constexpr Bool Eat ( AnsiChar InCharacter ) noexcept;
    constexpr Bool Eat ( FStringView InWord ) noexcept;
    constexpr void SkipSpaces () noexcept;
    constexpr void SkipInlineSpaces () noexcept;
    constexpr FTextLine ReadLine () noexcept;

    [[nodiscard]] constexpr Bool AtEnd () const noexcept;
    [[nodiscard]] constexpr AnsiChar Peek ( USize InAhead = 0U ) const noexcept;
    [[nodiscard]] constexpr FStringView Rest () const noexcept;
    [[nodiscard]] constexpr FStringView Since ( USize InStart ) const noexcept;
    [[nodiscard]] constexpr USize GetPos () const noexcept;
    [[nodiscard]] constexpr USize GetLine () const noexcept;
    [[nodiscard]] constexpr USize GetColumn () const noexcept;

private:

    FStringView Text;
    USize Pos       = 0U;
    USize CurLine   = 1U;
    USize CurColumn = 1U;
};

/** @brief Reads an ASCII identifier after whitespace and advances InOutOffset. */
[[nodiscard]] constexpr FStringView ReadIdentifier ( FStringView InSource, USize &InOutOffset ) noexcept;

/** @brief Reads an unsigned decimal integer after whitespace; overflow returns an empty value. */
template <typename TValue>
    requires Concepts::CIsUnsignedIntegral<TValue>
[[nodiscard]] constexpr TOptional<TValue> ReadUnsigned ( FStringView InSource, USize &InOutOffset ) noexcept;

/** @brief Normalizes CRLF and CR line endings to LF. */
[[nodiscard]] CORE_EXPORT FString NormalizeNewlines ( FStringView InSource ) noexcept;

/** @brief Replaces C-style comments by spaces while preserving newlines and source offsets. */
[[nodiscard]] CORE_EXPORT FString StripCStyleComments ( FStringView InSource ) noexcept;

} // namespace Lumen

#include "Inline/TextScanner.inl"
