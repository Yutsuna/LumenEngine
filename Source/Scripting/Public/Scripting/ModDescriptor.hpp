/**
 * @file ModDescriptor.hpp
 * @brief The `mod.toml` of a mod: what it is, which language runs it and what it may use.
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
     * @struct FModDescriptor
     * @brief The reflected schema of `<ModRoot>/<Name>/mod.toml`; an unknown key is an error.
     * @details The directory of a mod carries its name, so `Name` must match it.
     */
    struct FModDescriptor final
    {
        FString Name;                  /**< Letters, digits, `_` and `-`; the module of the mod is `Mod.<Name>`. */
        FString Version  = "0.1.0";    /**< Informational: no constraint is checked against it. */
        FString Language = "Lua";      /**< A registered language, by name. */
        FString Entry    = "Main";     /**< The script run on load, without extension: the language's extensions are tried. */
        TVector<FString> Dependencies; /**< Mods that must be loaded first; they are reloaded with it. */

        /** @brief Patterns over qualified API names (`World.*`, `Renderer.Create*`); a mod may use nothing else. */
        TVector<FString> Capabilities;

        Bool bHotReload = true; /**< Reloaded when one of its files changes while hot reload is on. */
    };

} // namespace Scripting

} // namespace Lumen
