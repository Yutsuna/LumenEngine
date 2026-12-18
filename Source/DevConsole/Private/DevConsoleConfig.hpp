/**
 * @file DevConsoleConfig.hpp
 * @brief The `[PluginConfigs.DevConsole]` section.
 */

#pragma once

#include <Core/CoreTypes.hpp>

#include <String/String.hpp>

namespace Lumen
{

namespace DevConsole
{

    /**
     * @struct FDevConsoleConfig
     * @brief Settings of the developer console, set with `--PluginConfigs.DevConsole.<Field>=<value>`.
     */
    struct FDevConsoleConfig final
    {
        Bool bEnabled           = true;  /**< Off: the console answers nothing and every registration is ignored. */
        Bool bShowCheats        = false; /**< Whether the variables and commands flagged as cheats can be used. */
        UInt32 HistoryLines     = 256U;  /**< Executed lines kept for `history`; zero keeps none. */
        UInt32 LogQueueCapacity = 1024U; /**< Log messages that can wait for the next frame; later ones are dropped. */
        FString HistoryFile;             /**< Where the history is kept between runs; empty keeps it in memory only. */
    };

} // namespace DevConsole

} // namespace Lumen
