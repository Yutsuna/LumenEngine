/**
 * @file ConsoleTextLayout.hpp
 * @brief Laying UTF-8 text out on the cell grid of a monospace font.
 */

#pragma once

#include <Core/CoreTypes.hpp>

#include <String/StringView.hpp>

#include <Templates/Vector.hpp>

namespace Lumen
{

namespace DevConsole
{

    /** @brief The cells InText takes on one line: one per code point, a malformed byte counting as one. */
    [[nodiscard]] USize CountColumns ( FStringView InText ) noexcept;

    /** @brief The rows a line of InLineColumns cells takes once wrapped: at least one, even for an empty line. */
    [[nodiscard]] USize CountWrappedRows ( USize InLineColumns, USize InColumns ) noexcept;

    /**
     * @brief Splits InText into rows of at most InColumns cells; a line break always ends a row.
     * @details The rows are views of InText, in order, without their line break. There is at least one.
     * @param InText The text to split.
     * @param InColumns Zero counts as one, so that a tiny window still lays out.
     */
    [[nodiscard]] TVector<FStringView> WrapText ( FStringView InText, USize InColumns ) noexcept;

} // namespace DevConsole

} // namespace Lumen
