/**
 * @file ConsoleCompletion.hpp
 * @brief Prefix completion over console names.
 */

#pragma once

#include <Core/CoreTypes.hpp>

#include <Memory/Span.hpp>

#include <String/String.hpp>
#include <String/StringView.hpp>

#include <Templates/Vector.hpp>

namespace Lumen
{

namespace DevConsole
{

    /**
     * @brief The candidates starting with InPrefix, compared case-insensitively.
     * @details Sorted case-insensitively, duplicates (same name, any casing) removed, spelling kept.
     *          An empty prefix selects every candidate.
     */
    [[nodiscard]] TVector<FString> CompleteConsolePrefix ( TSpan<const FString> InCandidates, FStringView InPrefix ) noexcept;

} // namespace DevConsole

} // namespace Lumen
