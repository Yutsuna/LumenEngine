/**
 * @file FileWatcher.cpp
 * @brief Implementation of the polling file watcher.
 */

#include <Filesystem/FileWatcher.hpp>

#include <Algo/Find.hpp>
#include <Algo/ForEach.hpp>
#include <Algo/Sort.hpp>

#include <utility>

/**
 * Public
 */

Lumen::Filesystem::FFileWatcher::FFileWatcher ( IFileSystem &InFileSystem ) noexcept : FileSystem( InFileSystem )
{
    /** Empty */
}

/* */

Lumen::TExpected<void, Lumen::Filesystem::EFileError> Lumen::Filesystem::FFileWatcher::Watch ( const FPath &InDirectory,
                                                                                               const Bool bInRecursive ) noexcept
{
    LUMEN_EXPECT( Files, Scan( InDirectory, bInRecursive, {} ) );

    FWatch NewWatch{ .Root = InDirectory, .Files = std::move( Files ), .bRecursive = bInRecursive };
    if ( FWatch *const Existing = Algo::FindIf( Watches, [&InDirectory] ( const FWatch &InWatch ) noexcept -> Bool
    {
        return InWatch.Root == InDirectory;
    } ) )
    {
        *Existing = std::move( NewWatch );
        return {};
    }
    Watches.push_back( std::move( NewWatch ) );
    return {};
}

/* */

void Lumen::Filesystem::FFileWatcher::Unwatch ( const FPath &InDirectory ) noexcept
{
    if ( const auto Found = Algo::FindIfOrNone( Watches.begin(), Watches.end(), [&InDirectory] ( const FWatch &InWatch ) noexcept
    {
        return InWatch.Root == InDirectory;
    } ) )
    {
        Watches.erase( *Found );
    }
}

/* */

void Lumen::Filesystem::FFileWatcher::Poll ( TVector<FFileChange> &OutChanges ) noexcept
{
    Algo::ForEach( Watches, [this, &OutChanges] ( FWatch &InOutWatch ) noexcept
    {
        TExpected<TVector<FFileSignature>, EFileError> Current = Scan( InOutWatch.Root, InOutWatch.bRecursive, InOutWatch.Files );

        /** INFO: A transient failure must not be reported as the removal of every file. */
        if ( not Current and not IsGone( InOutWatch.Root ) )
        {
            return;
        }

        TVector<FFileSignature> Files = std::move( Current ).ValueOr( TVector<FFileSignature>{} );
        AppendChanges( InOutWatch.Files, Files, OutChanges );
        InOutWatch.Files = std::move( Files );
    } );
}

/**
 * Private
 */

Lumen::TExpected<Lumen::TVector<Lumen::Filesystem::FFileWatcher::FFileSignature>, Lumen::Filesystem::EFileError>
Lumen::Filesystem::FFileWatcher::Scan ( const FPath &InRoot,
                                        const Bool bInRecursive,
                                        const TVector<FFileSignature> &InPrevious ) const noexcept
{
    TVector<FPath> Paths;
    LUMEN_TRY( FileSystem.ForEachEntry( InRoot, bInRecursive, [&Paths] ( const FPath &InPath, const Bool bInIsDirectory ) -> Bool
    {
        if ( not bInIsDirectory )
        {
            Paths.push_back( InPath );
        }
        return true;
    } ) );

    TVector<FFileSignature> Files;
    Files.reserve( Paths.size() );
    Algo::ForEach( Paths, [this, &InPrevious, &Files] ( const FPath &InPath ) noexcept
    {
        const TExpected<FFileStat, EFileError> Stat = FileSystem.GetStat( InPath );
        if ( Stat )
        {
            /** NOTE: A link to a directory is enumerated as a file. */
            if ( not Stat->bIsDirectory )
            {
                Files.push_back( { .Path = InPath, .Size = Stat->FileSize, .ModifiedTime = Stat->LastModifiedTime } );
            }
            return;
        }
        if ( Stat.Error() == EFileError::NotFound )
        {
            return;
        }

        const auto Known = Algo::LowerBound( InPrevious.begin(), InPrevious.end(), InPath.ToString(),
                                             [] ( const FFileSignature &InFile, const FString &InSearched ) noexcept -> Bool
        {
            return InFile.Path.ToString() < InSearched;
        } );
        if ( Known != InPrevious.end() and Known->Path == InPath )
        {
            Files.push_back( *Known );
        }
    } );

    Algo::Sort( Files, [] ( const FFileSignature &InLeft, const FFileSignature &InRight ) noexcept -> Bool
    {
        return InLeft.Path.ToString() < InRight.Path.ToString();
    } );
    return Files;
}

/* */

Lumen::Bool Lumen::Filesystem::FFileWatcher::IsGone ( const FPath &InRoot ) const noexcept
{
    const TExpected<void, EFileError> Probe = FileSystem.ForEachEntry( InRoot, false, [] ( const FPath &, const Bool ) -> Bool
    {
        return false;
    } );
    return not Probe and Probe.Error() == EFileError::NotFound;
}

/* */

void Lumen::Filesystem::FFileWatcher::AppendChanges ( const TVector<FFileSignature> &InPrevious,
                                                      const TVector<FFileSignature> &InCurrent,
                                                      TVector<FFileChange> &OutChanges ) noexcept
{
    auto Previous = InPrevious.begin();
    auto Current  = InCurrent.begin();

    /** INFO: Both snapshots are sorted by path, so one merge pass finds every difference. */
    while ( Previous != InPrevious.end() or Current != InCurrent.end() )
    {
        const Bool bAdded = Previous == InPrevious.end() or
                            ( Current != InCurrent.end() and Current->Path.ToString() < Previous->Path.ToString() );
        if ( bAdded )
        {
            OutChanges.push_back( { .Path = Current->Path, .Kind = EFileChangeKind::Added } );
            ++Current;
        }
        else if ( Current == InCurrent.end() or Previous->Path.ToString() < Current->Path.ToString() )
        {
            OutChanges.push_back( { .Path = Previous->Path, .Kind = EFileChangeKind::Removed } );
            ++Previous;
        }
        else
        {
            if ( Previous->Size != Current->Size or Previous->ModifiedTime != Current->ModifiedTime )
            {
                OutChanges.push_back( { .Path = Current->Path, .Kind = EFileChangeKind::Modified } );
            }
            ++Previous;
            ++Current;
        }
    }
}
