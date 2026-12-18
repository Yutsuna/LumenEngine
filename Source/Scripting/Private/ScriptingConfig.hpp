/**
 * @file ScriptingConfig.hpp
 * @brief The `[PluginConfigs.Scripting]` section.
 */

#pragma once

#include <Core/CoreTypes.hpp>

namespace Lumen
{

namespace Scripting
{

    /**
     * @struct FScriptingConfig
     * @brief Settings of the scripting provider, set with `--PluginConfigs.Scripting.<Field>=<value>`.
     */
    struct FScriptingConfig final
    {
        Bool bEnabled = true; /**< Off: no language can register, nothing is looked up and no console command exists. */
    };

} // namespace Scripting

} // namespace Lumen
