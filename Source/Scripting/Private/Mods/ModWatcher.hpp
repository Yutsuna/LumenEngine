/**
 * @file ModWatcher.hpp
 * @brief Noticing that the files of a mod changed.
 */

#pragma once

#include <Core/CoreTypes.hpp>

#include <Filesystem/FileWatcher.hpp>
#include <Filesystem/IFileSystem.hpp>
#include <Filesystem/Path.hpp>

#include <String/String.hpp>
#include <String/StringView.hpp>

#include <Templates/Vector.hpp>

namespace Lumen
{

namespace Scripting
{

    /**
     * @class FModWatcher
     * @brief Scans the directories of the mods it was given, and names the ones whose files changed.
     * @details An editor writes a file in several steps: a change is reported at the first scan that finds nothing new, so
     *          that a mod is never read half written.
     */
    class FModWatcher final
    {
    public:

        /** @param InPollSeconds The time between two scans. */
        FModWatcher ( Filesystem::IFileSystem &InFileSystem, Float64 InPollSeconds ) noexcept;

        /** @brief Watches a mod from the state its files have now; again for a mod already watched. */
        void Watch ( FStringView InMod, const Filesystem::FPath &InDirectory ) noexcept;

        /** @brief Forgets a mod and the changes seen in it. */
        void Unwatch ( FStringView InMod ) noexcept;

        /** @brief Called every frame; returns the mods whose files changed and then settled, mostly none. */
        [[nodiscard]] TVector<FString> Tick ( Float64 InDeltaSeconds ) noexcept;

    private:

        /**
         * @struct FWatchedMod
         * @brief One mod and the directory its files are in.
         */
        struct FWatchedMod final
        {
            FString Name;
            Filesystem::FPath Directory;
            Bool bChanged = false; /**< Changed at an earlier scan, not reported yet. */
        };

        /** @return The watched mod InFile belongs to; null when it belongs to none. */
        [[nodiscard]] FWatchedMod *FindOwner ( const Filesystem::FPath &InFile ) noexcept;

        Filesystem::FFileWatcher Watcher;
        const Float64 PollSeconds;
        TVector<FWatchedMod> Mods;
        Float64 Elapsed = 0.0;
    };

} // namespace Scripting

} // namespace Lumen
