/**
 * @file FilesystemUtils.hpp
 * @brief Search-path resolution helpers shared by filesystem consumers.
 */

#pragma once

#include <Core/CoreTypes.hpp>
#include <CoreExport.hpp>
#include <Filesystem/IFileSystem.hpp>
#include <Memory/Span.hpp>
#include <String/String.hpp>
#include <String/StringView.hpp>
#include <Templates/Optional.hpp>

namespace Lumen
{

namespace Filesystem
{

    /**
     * @brief Resolves a name against a parent directory and ordered search roots.
     * @param InFileSystem Filesystem used for existence checks.
     * @param InName Name or relative path to resolve; absolute names are checked as-is.
     * @param InParent Resolved path of the file containing the reference, or empty.
     * @param InSearchRoots Ordered roots tried after the parent directory.
     * @return The first existing candidate path, or an empty value when none exists.
     */
    [[nodiscard]] CORE_EXPORT TOptional<FPath> ResolveExistingPath ( const IFileSystem &InFileSystem,
                                                                     FStringView InName,
                                                                     FStringView InParent,
                                                                     TSpan<const FString> InSearchRoots ) noexcept;

    /**
     * @brief Resolves a name against ordered search roots only.
     * @param InFileSystem Filesystem used for existence checks.
     * @param InName Name or relative path to resolve.
     * @param InSearchRoots Ordered roots to try.
     * @return The first existing candidate path, or an empty value when none exists.
     */
    [[nodiscard]] CORE_EXPORT TOptional<FPath>
    ResolveExistingPath ( const IFileSystem &InFileSystem, FStringView InName, TSpan<const FString> InSearchRoots ) noexcept;

} // namespace Filesystem

} // namespace Lumen
