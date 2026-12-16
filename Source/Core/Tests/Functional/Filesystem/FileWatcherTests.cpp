/**
 * @file FileWatcherTests.cpp
 * @brief Functional tests for directory enumeration and the polling file watcher.
 */

#include <Filesystem/FileWatcher.hpp>
#include <Filesystem/MemoryFileSystem.hpp>

#include <Filesystem/Directory.hpp>
#include <Filesystem/File.hpp>

#include <Tests/UnitTest.hpp>

#include "FilesystemTestHelper.hpp"

namespace Lumen
{

namespace
{

    using Filesystem::EFileChangeKind;
    using Filesystem::EFileError;
    using Filesystem::FFileChange;
    using Filesystem::FFileWatcher;
    using Filesystem::FMemoryFileSystem;
    using Filesystem::FPath;

    /** @brief Forwards to a memory filesystem, with switchable stat and enumeration failures. */
    class FFlakyFileSystem final : public Filesystem::IFileSystem
    {
    public:

        FMemoryFileSystem Memory;
        Bool bFailStat        = false;
        Bool bFailEnumeration = false;

        [[nodiscard]] TExpected<TUniquePtr<Filesystem::IFileHandle>, EFileError> OpenFile (
            const FPath &InPath, const Filesystem::EFileAccess InAccess, const Filesystem::EFileMode InMode ) noexcept override
        {
            return Memory.OpenFile( InPath, InAccess, InMode );
        }

        [[nodiscard]] Bool FileExists ( const FPath &InPath ) const noexcept override
        {
            return Memory.FileExists( InPath );
        }

        [[nodiscard]] Bool DirectoryExists ( const FPath &InPath ) const noexcept override
        {
            return Memory.DirectoryExists( InPath );
        }

        TExpected<void, EFileError> DeleteFile ( const FPath &InPath ) noexcept override
        {
            return Memory.DeleteFile( InPath );
        }

        TExpected<void, EFileError> DeleteDirectory ( const FPath &InPath, const Bool bInRecursive ) noexcept override
        {
            return Memory.DeleteDirectory( InPath, bInRecursive );
        }

        TExpected<void, EFileError> CreateDirectory ( const FPath &InPath ) noexcept override
        {
            return Memory.CreateDirectory( InPath );
        }

        TExpected<void, EFileError> CreateDirectories ( const FPath &InPath ) noexcept override
        {
            return Memory.CreateDirectories( InPath );
        }

        TExpected<void, EFileError>
        CopyFile ( const FPath &InSource, const FPath &InDestination, const Bool bInOverwrite ) noexcept override
        {
            return Memory.CopyFile( InSource, InDestination, bInOverwrite );
        }

        TExpected<void, EFileError>
        MoveFile ( const FPath &InSource, const FPath &InDestination, const Bool bInOverwrite ) noexcept override
        {
            return Memory.MoveFile( InSource, InDestination, bInOverwrite );
        }

        [[nodiscard]] TExpected<Filesystem::FFileStat, EFileError> GetStat ( const FPath &InPath ) const noexcept override
        {
            if ( bFailStat )
            {
                return MakeUnexpected( EFileError::SharingViolation );
            }
            return Memory.GetStat( InPath );
        }

        [[nodiscard]] TExpected<void, EFileError>
        ForEachEntry ( const FPath &InPath,
                       const Bool bInRecursive,
                       const TFunction<Bool( const FPath &, Bool )> &InCallback ) const noexcept override
        {
            if ( bFailEnumeration )
            {
                return MakeUnexpected( EFileError::AccessDenied );
            }
            return Memory.ForEachEntry( InPath, bInRecursive, InCallback );
        }
    };

    [[nodiscard]] TVector<FFileChange> PollChanges ( FFileWatcher &InOutWatcher )
    {
        TVector<FFileChange> Changes;
        InOutWatcher.Poll( Changes );
        return Changes;
    }

    void CheckChange ( const FFileChange &InChange, const FStringView InPath, const EFileChangeKind InKind )
    {
        LUMEN_CHECK_EQ( InChange.Path.ToString(), FString( InPath ) );
        LUMEN_CHECK_TRUE( InChange.Kind == InKind );
    }

    /** @brief Lists a directory as "path" or "path/" for directories. */
    [[nodiscard]] TVector<FString>
    List ( const Filesystem::IFileSystem &InFileSystem, const FStringView InPath, const Bool bInRecursive )
    {
        TVector<FString> Entries;
        const auto Result = InFileSystem.ForEachEntry( FPath( InPath ), bInRecursive,
                                                       [&Entries] ( const FPath &InEntry, const Bool bInIsDirectory ) -> Bool
        {
            Entries.push_back( InEntry.ToString() + ( bInIsDirectory ? "/" : "" ) );
            return true;
        } );
        LUMEN_CHECK_HAS_VALUE( Result );
        return Entries;
    }

    LUMEN_TEST( CoreMemoryFileSystem, ForEachEntryListsImplicitDirectoriesOnce )
    {
        FMemoryFileSystem FileSystem;
        static_cast<void>( FileSystem.AddFile( "Root/a", "1" ) );
        static_cast<void>( FileSystem.AddFile( "Root/Sub/b", "1" ) );
        static_cast<void>( FileSystem.AddFile( "Root/Sub/c", "1" ) );
        static_cast<void>( FileSystem.AddFile( "Rooted/d", "1" ) );

        LUMEN_CHECK_TRUE( ( List( FileSystem, "Root", false ) == TVector<FString>{ "Root/Sub/", "Root/a" } ) );
        LUMEN_CHECK_TRUE(
            ( List( FileSystem, "Root", true ) == TVector<FString>{ "Root/Sub/", "Root/Sub/b", "Root/Sub/c", "Root/a" } ) );

        const auto Missing = FileSystem.ForEachEntry( FPath( "Absent" ), true, [] ( const FPath &, const Bool ) -> Bool
        {
            return true;
        } );
        LUMEN_CHECK_HAS_ERROR( Missing );
    }

    LUMEN_TEST( CoreFileWatcher, ReportsAddedModifiedAndRemovedInPathOrder )
    {
        FMemoryFileSystem FileSystem;
        static_cast<void>( FileSystem.AddFile( "Root/b", "same" ) );
        static_cast<void>( FileSystem.AddFile( "Root/c", "gone" ) );

        FFileWatcher Watcher( FileSystem );
        LUMEN_CHECK_HAS_VALUE( Watcher.Watch( FPath( "Root" ), false ) );
        LUMEN_CHECK_TRUE( PollChanges( Watcher ).empty() );

        static_cast<void>( FileSystem.AddFile( "Root/a", "new" ) );
        static_cast<void>( FileSystem.AddFile( "Root/b", "SAME" ) );
        static_cast<void>( FileSystem.DeleteFile( FPath( "Root/c" ) ) );

        const TVector<FFileChange> Changes = PollChanges( Watcher );
        LUMEN_CHECK_EQ( Changes.size(), 3U );
        CheckChange( Changes[0], "Root/a", EFileChangeKind::Added );
        CheckChange( Changes[1], "Root/b", EFileChangeKind::Modified );
        CheckChange( Changes[2], "Root/c", EFileChangeKind::Removed );
        LUMEN_CHECK_TRUE( PollChanges( Watcher ).empty() );
    }

    LUMEN_TEST( CoreFileWatcher, RecursionFollowsTheWatch )
    {
        FMemoryFileSystem FileSystem;
        static_cast<void>( FileSystem.AddFile( "Flat/a", "1" ) );
        static_cast<void>( FileSystem.AddFile( "Deep/a", "1" ) );

        FFileWatcher Watcher( FileSystem );
        LUMEN_CHECK_HAS_VALUE( Watcher.Watch( FPath( "Flat" ), false ) );
        LUMEN_CHECK_HAS_VALUE( Watcher.Watch( FPath( "Deep" ), true ) );

        static_cast<void>( FileSystem.AddFile( "Flat/Sub/b", "1" ) );
        static_cast<void>( FileSystem.AddFile( "Deep/Sub/b", "1" ) );

        const TVector<FFileChange> Changes = PollChanges( Watcher );
        LUMEN_CHECK_EQ( Changes.size(), 1U );
        CheckChange( Changes[0], "Deep/Sub/b", EFileChangeKind::Added );
    }

    LUMEN_TEST( CoreFileWatcher, RewatchReplacesTheBaselineAndUnwatchStops )
    {
        FMemoryFileSystem FileSystem;
        static_cast<void>( FileSystem.AddFile( "Root/a", "1" ) );

        FFileWatcher Watcher( FileSystem );
        LUMEN_CHECK_HAS_VALUE( Watcher.Watch( FPath( "Root" ), false ) );
        static_cast<void>( FileSystem.AddFile( "Root/b", "1" ) );
        LUMEN_CHECK_HAS_VALUE( Watcher.Watch( FPath( "Root" ), false ) );
        LUMEN_CHECK_TRUE( PollChanges( Watcher ).empty() );

        static_cast<void>( FileSystem.AddFile( "Root/c", "1" ) );
        LUMEN_CHECK_EQ( PollChanges( Watcher ).size(), 1U );

        Watcher.Unwatch( FPath( "Root" ) );
        Watcher.Unwatch( FPath( "Root" ) );
        static_cast<void>( FileSystem.AddFile( "Root/d", "1" ) );
        LUMEN_CHECK_TRUE( PollChanges( Watcher ).empty() );
    }

    LUMEN_TEST( CoreFileWatcher, MissingDirectoryIsAnErrorAndARemovedOneStaysWatched )
    {
        FMemoryFileSystem FileSystem;
        FFileWatcher Watcher( FileSystem );
        LUMEN_CHECK_HAS_ERROR( Watcher.Watch( FPath( "Root" ), true ) );

        static_cast<void>( FileSystem.AddFile( "Root/a", "1" ) );
        LUMEN_CHECK_HAS_VALUE( Watcher.Watch( FPath( "Root" ), true ) );

        static_cast<void>( FileSystem.DeleteFile( FPath( "Root/a" ) ) );
        TVector<FFileChange> Changes = PollChanges( Watcher );
        LUMEN_CHECK_EQ( Changes.size(), 1U );
        CheckChange( Changes[0], "Root/a", EFileChangeKind::Removed );

        static_cast<void>( FileSystem.AddFile( "Root/a", "1" ) );
        Changes = PollChanges( Watcher );
        LUMEN_CHECK_EQ( Changes.size(), 1U );
        CheckChange( Changes[0], "Root/a", EFileChangeKind::Added );
    }

    LUMEN_TEST( CoreFileWatcher, TransientFailuresKeepTheBaseline )
    {
        FFlakyFileSystem FileSystem;
        static_cast<void>( FileSystem.Memory.AddFile( "Root/a", "1" ) );

        FFileWatcher Watcher( FileSystem );
        LUMEN_CHECK_HAS_VALUE( Watcher.Watch( FPath( "Root" ), false ) );

        FileSystem.bFailEnumeration = true;
        LUMEN_CHECK_TRUE( PollChanges( Watcher ).empty() );
        FileSystem.bFailEnumeration = false;

        FileSystem.bFailStat = true;
        LUMEN_CHECK_TRUE( PollChanges( Watcher ).empty() );
        FileSystem.bFailStat = false;

        LUMEN_CHECK_TRUE( PollChanges( Watcher ).empty() );
    }

    LUMEN_TEST( CoreFileWatcher, DetectsChangesOnThePlatformFilesystem )
    {
        const Tests::FScopedTestDir Directory( "FileWatcher" );
        const FPath Nested = Directory.Path / "Sub";
        const FPath File   = Nested / "a";

        FFileWatcher Watcher( Filesystem::GetDefaultFileSystem() );
        LUMEN_CHECK_HAS_VALUE( Watcher.Watch( Directory.Path, true ) );

        LUMEN_CHECK_HAS_VALUE( Filesystem::FDirectory::CreateDirectories( Nested ) );
        LUMEN_CHECK_HAS_VALUE( Filesystem::FFile::WriteAllText( File, "1" ) );
        TVector<FFileChange> Changes = PollChanges( Watcher );
        LUMEN_CHECK_EQ( Changes.size(), 1U );
        CheckChange( Changes[0], File.ToString(), EFileChangeKind::Added );

        LUMEN_CHECK_HAS_VALUE( Filesystem::FFile::WriteAllText( File, "longer" ) );
        Changes = PollChanges( Watcher );
        LUMEN_CHECK_EQ( Changes.size(), 1U );
        CheckChange( Changes[0], File.ToString(), EFileChangeKind::Modified );

        LUMEN_CHECK_HAS_VALUE( Filesystem::FDirectory::Delete( Directory.Path, true ) );
        Changes = PollChanges( Watcher );
        LUMEN_CHECK_EQ( Changes.size(), 1U );
        CheckChange( Changes[0], File.ToString(), EFileChangeKind::Removed );
    }

} // namespace

} // namespace Lumen
