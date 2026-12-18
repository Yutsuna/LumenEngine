/**
 * @file ModDescriptorReader.hpp
 * @brief Reading and validating the `mod.toml` of a mod directory.
 */

#pragma once

#include <Core/CoreTypes.hpp>

#include <Filesystem/IFileSystem.hpp>
#include <Filesystem/Path.hpp>

#include <Script/ScriptError.hpp>

#include <Scripting/ModDescriptor.hpp>

#include <String/String.hpp>
#include <String/StringView.hpp>

namespace Lumen
{

namespace Scripting
{

    /** @brief The descriptor file every mod directory carries. */
    inline constexpr FStringView ModDescriptorFile = "mod.toml";

    /** @brief The prefix of the engine module each mod runs as: `Mod.Rainbow`. */
    inline constexpr FStringView ModModulePrefix = "Mod.";

    /** @brief Letters, digits, `_` and `-`, not starting with `-`: safe as a directory name and as a module name. */
    [[nodiscard]] Bool IsValidModName ( FStringView InName ) noexcept;

    [[nodiscard]] FString MakeModModuleName ( FStringView InModName );

    /**
     * @brief Reads `<InDirectory>/mod.toml` and checks it against the directory.
     * @return The descriptor; `UnknownName` without a file, `InvalidArguments` naming the file and the problem otherwise.
     */
    [[nodiscard]] Script::TScriptResult<FModDescriptor> ReadModDescriptor ( Filesystem::IFileSystem &InFileSystem,
                                                                            const Filesystem::FPath &InDirectory ) noexcept;

} // namespace Scripting

} // namespace Lumen
