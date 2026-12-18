/**
 * @file DevConsoleConfig.hpp
 * @brief The `[PluginConfigs.DevConsole]` section.
 */

#pragma once

#include <Core/CoreTypes.hpp>

#include <Generic/GenericApplicationInput.hpp>

#include <String/String.hpp>

#include <Templates/Vector.hpp>

namespace Lumen
{

namespace DevConsole
{

    /**
     * @enum EConsoleTheme
     * @brief The Catppuccin flavor the console view draws with.
     */
    enum class EConsoleTheme : UInt8
    {
        Latte,
        Frappe,
        Macchiato,
        Mocha,
    };

    /**
     * @struct FDevConsoleConfig
     * @brief Settings of the developer console and of its view, set with `--PluginConfigs.DevConsole.<Field>=<value>`.
     */
    struct FDevConsoleConfig final
    {
        Bool bEnabled           = true;  /**< Off: the console answers nothing and every registration is ignored. */
        Bool bShowCheats        = false; /**< Whether the variables and commands flagged as cheats can be used. */
        UInt32 HistoryLines     = 256U;  /**< Executed lines kept for `history`; zero keeps none. */
        UInt32 LogQueueCapacity = 1024U; /**< Log messages that can wait for the next frame; later ones are dropped. */
        FString HistoryFile;             /**< Where the history is kept between runs; empty keeps it in memory only. */

        EConsoleTheme Theme = EConsoleTheme::Mocha; /**< Catppuccin flavor of the view. */

        /** The keys that open and close the view, by physical position: `GraveAccent` is the one above Tab on any layout. */
        TVector<EKeys::Type> ToggleKeys = { EKeys::GraveAccent };
        UInt32 ScrollbackLines          = 2048U; /**< Output lines the view keeps; the oldest go first. */
    };

} // namespace DevConsole

} // namespace Lumen
