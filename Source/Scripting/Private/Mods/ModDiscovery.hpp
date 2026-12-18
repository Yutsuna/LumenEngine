/**
 * @file ModDiscovery.hpp
 * @brief Finding the mods installed under the mod roots.
 */

#pragma once

#include <Core/CoreTypes.hpp>

#include <Filesystem/IFileSystem.hpp>
#include <Filesystem/Path.hpp>

#include <Memory/Span.hpp>

#include <Scripting/ModDescriptor.hpp>

#include <String/String.hpp>

#include <Templates/Vector.hpp>

namespace Lumen
{

namespace Scripting
{

    /**
     * @struct FDiscoveredMod
     * @brief An installed mod: its descriptor and the directory it was read from.
     */
    struct FDiscoveredMod final
    {
        FModDescriptor Descriptor;
        Filesystem::FPath Directory;
    };

    /**
     * @struct FModDiscoveryIssue
     * @brief A directory that carries a `mod.toml` and still is not a usable mod.
     */
    struct FModDiscoveryIssue final
    {
        FString Directory;
        FString Message;
    };

    /**
     * @struct FModDiscovery
     * @brief The outcome of one scan.
     */
    struct FModDiscovery final
    {
        TVector<FDiscoveredMod> Mods; /**< In root order, then directory order. */
        TVector<FModDiscoveryIssue> Issues;
    };

    /**
     * @brief Scans each root for sub-directories holding a `mod.toml`.
     * @details A missing root is normal and silent, a directory without `mod.toml` is not a mod, an invalid descriptor
     *          is an issue. A name already found in an earlier root wins: the later one is an issue naming the winner.
     */
    [[nodiscard]] FModDiscovery DiscoverMods ( Filesystem::IFileSystem &InFileSystem, TSpan<const FString> InRoots ) noexcept;

} // namespace Scripting

} // namespace Lumen
