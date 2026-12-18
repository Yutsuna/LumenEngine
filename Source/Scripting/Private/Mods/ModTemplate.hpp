/**
 * @file ModTemplate.hpp
 * @brief Creating a mod from the template directory.
 */

#pragma once

#include <Filesystem/IFileSystem.hpp>
#include <Filesystem/Path.hpp>

#include <Script/ScriptError.hpp>

#include <String/StringView.hpp>

namespace Lumen
{

namespace Scripting
{

    /**
     * @brief Copies InTemplate to InTarget, with the name of the mod in place of `@ModName@` in every file.
     * @details The files of a template are text. A copy that fails half way is removed: either the mod is whole or it
     *          is not there.
     * @param InFileSystem Where both directories live.
     * @param InTemplate The template, a mod directory itself.
     * @param InTarget The directory of the new mod; `Collision` when it exists.
     * @param InName The name of the new mod, already checked.
     * @param InLanguage The language asked for; empty takes the template's, another one is `Rejected`.
     */
    [[nodiscard]] Script::TScriptResult<void> CreateModFromTemplate ( Filesystem::IFileSystem &InFileSystem,
                                                                      const Filesystem::FPath &InTemplate,
                                                                      const Filesystem::FPath &InTarget,
                                                                      FStringView InName,
                                                                      FStringView InLanguage ) noexcept;

} // namespace Scripting

} // namespace Lumen
