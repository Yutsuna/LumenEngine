/**
 * @file ConsoleCompletionBrowser.hpp
 * @brief Cycling the candidates of a completion from the input line.
 */

#pragma once

#include <Core/CoreTypes.hpp>

#include <Memory/Span.hpp>

#include <String/String.hpp>

#include <Templates/Optional.hpp>
#include <Templates/Vector.hpp>

namespace Lumen
{

namespace DevConsole
{

    /**
     * @class FConsoleCompletionBrowser
     * @brief Walks the candidates of one completion, from the list shown to the one put before the caret.
     */
    class FConsoleCompletionBrowser final
    {
    public:

        /** @brief Arms the walk over InCandidates; an empty list disarms it. */
        void Begin ( TVector<FString> InCandidates ) noexcept;

        /** @brief Forgets the walk: the next Tab completes from the text again. */
        void End () noexcept;

    public:

        [[nodiscard]] Bool IsCycling () const noexcept;

        /** @brief The candidates in the order they were received; empty outside a walk. */
        [[nodiscard]] TSpan<const FString> GetCandidates () const noexcept;

        /** @return The index of the last candidate landed on; the count before the first step. */
        [[nodiscard]] USize GetSelection () const noexcept;

        /**
         * @brief Moves to the next candidate, or the previous one, wrapping at both ends.
         * @return The candidate to put before the caret; empty outside a walk.
         */
        [[nodiscard]] TOptional<FString> Step ( Bool bInBack ) noexcept;

    private:

        TVector<FString> Candidates;
        USize Selection = 0ULL; /**< == Candidates.size() until the first step: no candidate inserted yet. */
    };

} // namespace DevConsole

} // namespace Lumen
