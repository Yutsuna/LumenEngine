/**
 * @file ConsoleLineEditor.hpp
 * @brief The text being typed in the console and its caret.
 */

#pragma once

#include <Core/CoreTypes.hpp>

#include <String/String.hpp>
#include <String/StringView.hpp>

#include <Templates/Vector.hpp>

namespace Lumen
{

namespace DevConsole
{

    /**
     * @class FConsoleLineEditor
     * @brief Edits a text of one or several lines, by code point.
     * @details Knows neither keys nor drawing. The caret stands between two code points; the text goes in and out as UTF-8.
     */
    class FConsoleLineEditor final
    {
    public:

        /** @brief Replaces the whole text and puts the caret at its end; malformed bytes become U+FFFD. */
        void SetText ( FStringView InText ) noexcept;

        /** @brief Replaces what stands before the caret, which ends after InText; the rest is kept. */
        void ReplaceBeforeCaret ( FStringView InText ) noexcept;

        void Clear () noexcept;

        /** @brief Types one code point at the caret; '\n' starts a new line. */
        void Insert ( UInt32 InCodePoint ) noexcept;

        /** @brief Deletes the code point before the caret. */
        void EraseBackward () noexcept;

        /** @brief Deletes the code point after the caret. */
        void EraseForward () noexcept;

        void MoveLeft () noexcept;
        void MoveRight () noexcept;

        /** @brief To the start of the word the caret is in or after. */
        void MoveWordLeft () noexcept;

        /** @brief To the end of the word the caret is in or before. */
        void MoveWordRight () noexcept;

        void MoveToLineStart () noexcept;
        void MoveToLineEnd () noexcept;

        /**
         * @brief To the line above, at the same column or at its end.
         * @return False on the first line: the caret did not move.
         */
        Bool MoveUp () noexcept;

        /**
         * @brief To the line below, at the same column or at its end.
         * @return False on the last line: the caret did not move.
         */
        Bool MoveDown () noexcept;

    public:

        [[nodiscard]] FString GetText () const noexcept;

        /** @brief The text up to the caret; its size is the byte offset of the caret in GetText(). */
        [[nodiscard]] FString GetTextBeforeCaret () const noexcept;

    private:

        /** @brief The index of the first code point of the line InIndex stands on. */
        [[nodiscard]] USize FindLineStart ( USize InIndex ) const noexcept;

        /** @brief The index of the line break ending the line InIndex stands on, or the end of the text. */
        [[nodiscard]] USize FindLineEnd ( USize InIndex ) const noexcept;

        /** @brief The first InCount code points, as UTF-8. */
        [[nodiscard]] FString Encode ( USize InCount ) const noexcept;

        TVector<UInt32> CodePoints;
        USize Caret = 0ULL;
    };

} // namespace DevConsole

} // namespace Lumen
