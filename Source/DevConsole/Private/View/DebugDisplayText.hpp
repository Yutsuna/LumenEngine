/**
 * @file DebugDisplayText.hpp
 * @brief The lines the debug display shows, from the statistics of the engine. Units are written here only.
 */

#pragma once

#include <Core/CoreTypes.hpp>

#include <Script/ScriptValue.hpp>

#include <Services/DebugService.hpp>

#include <String/String.hpp>

#include <Templates/Vector.hpp>

namespace Lumen
{

namespace DevConsole
{

    /**
     * @enum EDebugDisplaySeverity
     * @brief How much a line deserves a look.
     */
    enum class EDebugDisplaySeverity : UInt8
    {
        Normal,
        Warning,  /**< Something is getting close to its limit. */
        Critical, /**< The limit is reached, or something was lost. */
    };

    /**
     * @struct FDebugDisplayLine
     * @brief One line of the display.
     */
    struct FDebugDisplayLine final
    {
        FString Text;
        EDebugDisplaySeverity Severity = EDebugDisplaySeverity::Normal;
    };

    /**
     * @brief The lines of every level up to InLevel, then one line per named statistic.
     * @details A statistic without a value is left out, and so is a line that has none left.
     * @param InLevel 1: is it smooth? 2: what limits it? 3: what fills up? 4: what does the engine hold and lose?
     * @param InNamed The names asked on top of the level and their values, as Debug.FindStats answers.
     */
    [[nodiscard]] TVector<FDebugDisplayLine>
    MakeDebugDisplayLines ( const FDebugStats &InStats, UInt32 InLevel, const Script::FValue &InNamed ) noexcept;

} // namespace DevConsole

} // namespace Lumen
