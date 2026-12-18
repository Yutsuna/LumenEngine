/**
 * @file ModWatcher.cpp
 * @brief Mod file watching.
 */

#include <Mods/ModWatcher.hpp>

#include <Algo/Find.hpp>
#include <Algo/ForEach.hpp>

#include <Logging/Logger.hpp>

#include <String/StringUtils.hpp>

LUMEN_LOG_DEFINE_CATEGORY( LogModWatcher, "Mods" );

/**
 * Public
 */

Lumen::Scripting::FModWatcher::FModWatcher ( Filesystem::IFileSystem &InFileSystem, const Float64 InPollSeconds ) noexcept
    : Watcher( InFileSystem ), PollSeconds( InPollSeconds )
{
    /* */
}

/* */

void Lumen::Scripting::FModWatcher::Watch ( const FStringView InMod, const Filesystem::FPath &InDirectory ) noexcept
{
    Unwatch( InMod );
    if ( not Watcher.Watch( InDirectory, true ) )
    {
        LUMEN_LOG_WARNING( LogModWatcher, "Mod '{}': its files cannot be watched, it will not reload by itself.", InMod );
        return;
    }
    Mods.push_back( FWatchedMod{ .Name = FString( InMod ), .Directory = InDirectory } );
}

/* */

void Lumen::Scripting::FModWatcher::Unwatch ( const FStringView InMod ) noexcept
{
    std::erase_if( Mods, [this, InMod] ( const FWatchedMod &InWatched ) noexcept -> Bool
    {
        if ( not EqualsIgnoreCase( InWatched.Name, InMod ) )
        {
            return false;
        }
        Watcher.Unwatch( InWatched.Directory );
        return true;
    } );
}

/* */

Lumen::TVector<Lumen::FString> Lumen::Scripting::FModWatcher::Tick ( const Float64 InDeltaSeconds ) noexcept
{
    Elapsed += InDeltaSeconds;
    if ( Mods.empty() or Elapsed < PollSeconds )
    {
        return {};
    }
    Elapsed = 0.0;

    TVector<Filesystem::FFileChange> Changes;
    Watcher.Poll( Changes );
    Algo::ForEach( Changes, [this] ( const Filesystem::FFileChange &InChange ) noexcept
    {
        if ( FWatchedMod *const Owner = FindOwner( InChange.Path ) )
        {
            Owner->bChanged = true;
        }
    } );

    TVector<FString> Settled;
    if ( Changes.empty() )
    {
        Algo::ForEach( Mods, &FWatchedMod::bChanged, [&Settled] ( FWatchedMod &InMod ) noexcept
        {
            InMod.bChanged = false;
            Settled.push_back( InMod.Name );
        } );
    }
    return Settled;
}

/**
 * Private
 */

Lumen::Scripting::FModWatcher::FWatchedMod *Lumen::Scripting::FModWatcher::FindOwner ( const Filesystem::FPath &InFile ) noexcept
{
    return Algo::FindIf( Mods, [&InFile] ( const FWatchedMod &InMod ) noexcept -> Bool
    {
        /** NOTE: With its separator: `Mods/Rain` does not own the files of `Mods/Rainbow`. */
        return InFile.ToString().starts_with( InMod.Directory.ToString() + "/" );
    } );
}
