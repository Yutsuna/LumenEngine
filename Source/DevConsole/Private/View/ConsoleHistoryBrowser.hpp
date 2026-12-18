/**
 * @file ConsoleHistoryBrowser.hpp
 * @brief Walking the executed lines from the input line.
 */

#pragma once

#include <Core/CoreTypes.hpp>

#include <String/String.hpp>

#include <Templates/Optional.hpp>
#include <Templates/Vector.hpp>

namespace Lumen
{

namespace DevConsole
{

    /**
     * @class FConsoleHistoryBrowser
     * @brief Goes back and forth in a history, from and to the line being typed when the walk began.
     */
    class FConsoleHistoryBrowser final
    {
    public:

        /** @brief Starts a walk at the end of InLines (oldest first); InDraft is what coming back to the end restores. */
        void Begin ( TVector<FString> InLines, FString InDraft ) noexcept;

        /** @brief Forgets the walk: the next one begins again. */
        void End () noexcept;

    public:

        [[nodiscard]] Bool IsBrowsing () const noexcept;

        /** @return The line before the current one; empty at the oldest. */
        [[nodiscard]] TOptional<FString> GoBack () noexcept;

        /** @return The line after the current one, the draft past the latest; empty when already there. */
        [[nodiscard]] TOptional<FString> GoForward () noexcept;

    private:

        TVector<FString> Lines; /**< The history, then the draft; empty outside a walk. */
        USize Position = 0ULL;
    };

} // namespace DevConsole

} // namespace Lumen
