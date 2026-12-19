/**
 * @file FileWatcher.hpp
 * @brief Polling file change detection over an IFileSystem.
 */

#pragma once

#include <Core/CoreTypes.hpp>
#include <Core/NonCopyable.hpp>
#include <CoreExport.hpp>

#include <Filesystem/FileTypes.hpp>
#include <Filesystem/IFileSystem.hpp>
#include <Filesystem/Path.hpp>

#include <Templates/Expected.hpp>
#include <Templates/Vector.hpp>

namespace Lumen
{

namespace Filesystem
{

    /**
     * @enum EFileChangeKind
     * @brief How a watched file differs from the previous snapshot.
     */
    enum class EFileChangeKind : UInt8
    {
        Added,
        Modified,
        Removed,
    };

    /**
     * @struct FFileChange
     * @brief One file that changed between two polls.
     */
    struct FFileChange
    {
        FPath Path;
        EFileChangeKind Kind = EFileChangeKind::Added;
    };

    /**
     * @class FFileWatcher
     * @brief Polls watched directories and reports the files that were added, modified or removed.
     * @details Uses no OS notification API and starts no thread: the owner calls Poll. A modification is a change of
     *          size or write time, so a same-size rewrite within the timestamp resolution goes unnoticed. Not thread-safe.
     */
    class CORE_EXPORT FFileWatcher final : public FNonCopyable
    {
    public:

        /** @brief Watches through InFileSystem, which must outlive the watcher. */
        explicit FFileWatcher ( IFileSystem &InFileSystem ) noexcept;

        /**
         * @brief Records the current files of InDirectory as the baseline for the next polls.
         * @details Watching an already watched directory replaces its baseline and recursion; on failure it is kept.
         */
        [[nodiscard]] TExpected<void, EFileError> Watch ( const FPath &InDirectory, Bool bInRecursive ) noexcept;

        /** @brief Stops watching InDirectory; no-op when it is not watched. */
        void Unwatch ( const FPath &InDirectory ) noexcept;

        /**
         * @brief Rescans every watched directory and appends the changes, sorted by path within each directory.
         * @details A removed directory reports all its files as Removed and stays watched. A directory that cannot be
         *          scanned for any other reason keeps its baseline and reports nothing until the next successful poll.
         */
        void Poll ( TVector<FFileChange> &OutChanges ) noexcept;

    private:

        struct FFileSignature
        {
            FPath Path;
            UInt64 Size         = 0ULL;
            UInt64 ModifiedTime = 0ULL;
        };

        struct FWatch
        {
            FPath Root;
            TVector<FFileSignature> Files; ///< Sorted by path.
            Bool bRecursive = false;
        };

        /** @brief Snapshots a directory; InPrevious supplies the signature of files that cannot be stat'ed right now. */
        [[nodiscard]] TExpected<TVector<FFileSignature>, EFileError>
        Scan ( const FPath &InRoot, Bool bInRecursive, const TVector<FFileSignature> &InPrevious ) const noexcept;

        [[nodiscard]] Bool IsGone ( const FPath &InRoot ) const noexcept;

        static void AppendChanges ( const TVector<FFileSignature> &InPrevious,
                                    const TVector<FFileSignature> &InCurrent,
                                    TVector<FFileChange> &OutChanges ) noexcept;

    private:

        IFileSystem &FileSystem;
        TVector<FWatch> Watches;
    };

} // namespace Filesystem

} // namespace Lumen
