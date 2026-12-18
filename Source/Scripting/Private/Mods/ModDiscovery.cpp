/**
 * @file ModDiscovery.cpp
 * @brief Finding the mods installed under the mod roots.
 */

#include <Mods/ModDiscovery.hpp>

#include <Algo/Find.hpp>
#include <Algo/Sort.hpp>

#include <Mods/ModDescriptorReader.hpp>

#include <String/StringUtils.hpp>

#include <format>

/**
 * Public
 */

Lumen::Scripting::FModDiscovery Lumen::Scripting::DiscoverMods ( Filesystem::IFileSystem &InFileSystem,
                                                                 const TSpan<const FString> InRoots ) noexcept
{
    FModDiscovery Discovery;

    for ( const FString &Root : InRoots )
    {
        const Filesystem::FPath RootPath( Root );
        if ( not InFileSystem.DirectoryExists( RootPath ) )
        {
            continue;
        }

        TVector<Filesystem::FPath> Directories;
        const auto Listed = InFileSystem.ForEachEntry(
            RootPath, false, [&Directories] ( const Filesystem::FPath &InEntry, const Bool bInDirectory )
        {
            if ( bInDirectory )
            {
                Directories.push_back( InEntry );
            }
            return true;
        } );
        if ( not Listed )
        {
            Discovery.Issues.push_back( FModDiscoveryIssue{ .Directory = Root, .Message = "the directory cannot be listed." } );
            continue;
        }

        /** NOTE: Directory order is the platform's: sorting keeps the winner of a name clash the same everywhere. */
        Algo::Sort( Directories, [] ( const Filesystem::FPath &InLeft, const Filesystem::FPath &InRight ) noexcept
        {
            return InLeft.ToString() < InRight.ToString();
        } );

        for ( const Filesystem::FPath &Directory : Directories )
        {
            if ( not InFileSystem.FileExists( Directory / ModDescriptorFile ) )
            {
                continue;
            }

            Script::TScriptResult<FModDescriptor> Read = ReadModDescriptor( InFileSystem, Directory );
            if ( not Read )
            {
                Discovery.Issues.push_back(
                    FModDiscoveryIssue{ .Directory = Directory.ToString(), .Message = Read.Error().Message } );
                continue;
            }

            const FDiscoveredMod *const Holder = Algo::FindIf( Discovery.Mods, [&Read] ( const FDiscoveredMod &InMod ) noexcept
            {
                return EqualsIgnoreCase( InMod.Descriptor.Name, Read->Name );
            } );
            if ( Holder != nullptr )
            {
                Discovery.Issues.push_back( FModDiscoveryIssue{
                    .Directory = Directory.ToString(),
                    .Message   = std::format( "the mod '{}' is already installed in '{}'.", Read->Name, Holder->Directory ) } );
                continue;
            }
            Discovery.Mods.push_back( FDiscoveredMod{ .Descriptor = std::move( *Read ), .Directory = Directory } );
        }
    }
    return Discovery;
}
