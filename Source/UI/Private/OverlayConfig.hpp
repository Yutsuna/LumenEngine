/**
 * @file OverlayConfig.hpp
 * @brief The `[PluginConfigs.UI]` section.
 */

#pragma once

#include <Core/CoreTypes.hpp>

#include <String/String.hpp>

namespace Lumen
{

namespace UI
{

    /**
     * @struct FOverlayConfig
     * @brief Settings of the overlay, set with `--PluginConfigs.UI.<Field>=<value>`.
     */
    struct FOverlayConfig final
    {
        Bool bEnabled = true; /**< Off: layers are ignored and no font is baked. */

        /** Font baked for the overlay, relative to the executable directory (a packaged resource of the Content module). */
        FString FontFile = "Lumen/Fonts/JetBrainsMono-Regular.ttf";
        /** Logical reference height at unit content scale; the physical atlas height follows the current window DPI. */
        UInt32 FontPixelHeight = 16U;

        /** Order of the overlay among the post features; the lowest runs first. */
        Int32 PostFeatureOrder = 1000;
    };

} // namespace UI

} // namespace Lumen
