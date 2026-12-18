/**
 * @file ConsoleScrollback.hpp
 * @brief The lines the console view keeps, and the part of them it shows.
 */

#pragma once

#include <Core/CoreTypes.hpp>

#include <Services/ConsoleService.hpp>

#include <String/StringView.hpp>

#include <Templates/Vector.hpp>

namespace Lumen
{

namespace DevConsole
{

    /**
     * @struct FConsoleRow
     * @brief One row of the view: a line, or a piece of a line wider than the view.
     */
    struct FConsoleRow final
    {
        FStringView Text; /**< Valid until the scrollback changes. */
        EConsoleLineKind Kind = EConsoleLineKind::Log;
    };

    /**
     * @class FConsoleScrollback
     * @brief Bounded output lines wrapped to a grid of cells, with a scroll position counted in rows from the latest.
     * @details Scrolled up, the rows on screen stay where they are while new lines arrive below them.
     */
    class FConsoleScrollback final
    {
    public:

        /** @param InCapacity The lines kept, the oldest dropped beyond; at least one. */
        explicit FConsoleScrollback ( USize InCapacity ) noexcept;

        /** @brief Appends one line; its tabulations become spaces, so that a cell is always one code point. */
        void Add ( FConsoleOutputLine InLine ) noexcept;

        void Clear () noexcept;

        /** @brief Gives the size of the grid the rows are laid out on. */
        void Resize ( USize InColumns, USize InRows ) noexcept;

        /** @brief Moves by InRows, towards the oldest line when positive. */
        void Scroll ( ISize InRows ) noexcept;

        /** @brief Moves by InPages times the height of the view, less a row so that the eye keeps its place. */
        void ScrollPages ( ISize InPages ) noexcept;

        void ScrollToLatest () noexcept;

    public:

        /** @brief The rows on screen, the lowest first. */
        [[nodiscard]] TVector<FConsoleRow> GetVisibleRows () const noexcept;

        /** @brief The rows all the kept lines take. */
        [[nodiscard]] USize GetRowCount () const noexcept;

        /** @brief The rows hidden below the view; zero when the latest line shows. */
        [[nodiscard]] USize GetScroll () const noexcept;

    private:

        /**
         * @struct FEntry
         * @brief A kept line and its width, so that counting rows never decodes the text again.
         */
        struct FEntry final
        {
            FConsoleOutputLine Line;
            USize Columns = 0ULL;
        };

        /** @brief The line InAge lines older than the latest. */
        [[nodiscard]] const FEntry &GetEntry ( USize InAge ) const noexcept;

        [[nodiscard]] USize CountRows ( const FEntry &InEntry ) const noexcept;
        void ClampScroll () noexcept;

        TVector<FEntry> Entries; /**< A ring once full: the oldest line is then also the next one replaced. */
        USize Capacity  = 1ULL;
        USize Oldest    = 0ULL;
        USize RowCount  = 0ULL;
        USize Columns   = 1ULL;
        USize Rows      = 1ULL;
        USize RowOffset = 0ULL;
    };

} // namespace DevConsole

} // namespace Lumen
