/**
 * @file ScriptingConfig.hpp
 * @brief The `[PluginConfigs.Scripting]` section.
 */

#pragma once

#include <Core/CoreTypes.hpp>

#include <String/String.hpp>

#include <Templates/Vector.hpp>

namespace Lumen
{

namespace Scripting
{

    /**
     * @struct FScriptingConfig
     * @brief Settings of the scripting provider, set with `--PluginConfigs.Scripting.<Field>=<value>`.
     * @details A path left empty is resolved against the directory of the executable, where the build packages the
     *          engine content; the mods against the resource directory of the game, which no other game reads.
     */
    struct FScriptingConfig final
    {
        Bool bEnabled = true; /**< Off: no language can register, nothing is looked up and no console command exists. */

        Bool bLoadMods = true; /**< Load the installed mods at the first frame (`Mod.Load` works either way). */

        /** The language of the console's own context (`lua`, `run`), when no mod is attached: a registered language name. */
        FString ConsoleLanguage = "Lua";

        /** Directories holding one sub-directory per mod; new mods go in the first. Empty: `<Game>.resources/Mods`. */
        TVector<FString> ModRoots;

        FString ModTemplateDirectory; /**< What `Mod.New` copies. Empty: `<exe>/Lumen/ModTemplate`. */
        FString StdLibraryDirectory;  /**< Script library every mod may load from. Empty: `<exe>/Lumen/Scripts/Std`. */

        UInt64 ModInstructionBudget =
            20000000ULL; /**< Per call into a mod: a runaway loop ends in `BudgetExceeded`. 0 = no limit. */
        UInt64 ModMemoryBudgetBytes = 67108864ULL; /**< Per mod. 0 = no limit. */

        Float64 ModPollSeconds = 0.5; /**< Between two scans of the mod files while hot reload is on. */
    };

} // namespace Scripting

} // namespace Lumen
