/**
 * @file ModDescriptorTests.cpp
 * @brief Reading `mod.toml`, finding the installed mods and ordering them by their dependencies.
 */

#include <Mods/ModDescriptorReader.hpp>
#include <Mods/ModDiscovery.hpp>
#include <Mods/ModLoadOrder.hpp>

#include <Filesystem/MemoryFileSystem.hpp>

#include <Tests/UnitTest.hpp>

namespace Lumen
{

namespace
{

    [[nodiscard]] Bool Contains ( const FString &InText, const FStringView InPart ) noexcept
    {
        return InText.find( InPart ) != FString::npos;
    }

    [[nodiscard]] FString Descriptor ( const FStringView InName, const FStringView InExtra = {} )
    {
        FString Text = "Name = \"";
        Text += InName;
        Text += "\"\nLanguage = \"Fake\"\n";
        Text += InExtra;
        return Text;
    }

    [[nodiscard]] Scripting::FModDescriptor Mod ( const FStringView InName, const TVector<FString> &InDependencies = {} )
    {
        Scripting::FModDescriptor Result;
        Result.Name         = FString( InName );
        Result.Dependencies = InDependencies;
        return Result;
    }

} // namespace

LUMEN_TEST( ModDescriptor, ReadsEveryFieldAndKeepsTheDefaultsOfTheOthers )
{
    Filesystem::FMemoryFileSystem Files;
    LUMEN_CHECK_HAS_VALUE(
        Files.AddFile( "Mods/Rainbow/mod.toml",
                       "Name = \"Rainbow\"\nVersion = \"1.2.0\"\nLanguage = \"Fake\"\nEntry = \"Start\"\n"
                       "Dependencies = [\"Base\"]\nCapabilities = [\"World.*\", \"Console.*\"]\nbHotReload = false\n" ) );

    const auto Read = Scripting::ReadModDescriptor( Files, Filesystem::FPath( "Mods/Rainbow" ) );
    LUMEN_CHECK_HAS_VALUE( Read );
    LUMEN_CHECK_EQ( Read->Name, FString( "Rainbow" ) );
    LUMEN_CHECK_EQ( Read->Version, FString( "1.2.0" ) );
    LUMEN_CHECK_EQ( Read->Entry, FString( "Start" ) );
    LUMEN_CHECK_EQ( Read->Dependencies.size(), 1ULL );
    LUMEN_CHECK_EQ( Read->Capabilities.size(), 2ULL );
    LUMEN_CHECK_FALSE( Read->bHotReload );

    LUMEN_CHECK_HAS_VALUE( Files.AddFile( "Mods/Plain/mod.toml", Descriptor( "Plain" ) ) );
    const auto Plain = Scripting::ReadModDescriptor( Files, Filesystem::FPath( "Mods/Plain" ) );
    LUMEN_CHECK_HAS_VALUE( Plain );
    LUMEN_CHECK_EQ( Plain->Entry, FString( "Main" ) );
    LUMEN_CHECK_TRUE( Plain->bHotReload );
    LUMEN_CHECK_TRUE( Plain->Capabilities.empty() );
}

LUMEN_TEST( ModDescriptor, RefusesWhatCannotBeTheModOfThatDirectory )
{
    Filesystem::FMemoryFileSystem Files;
    LUMEN_CHECK_HAS_VALUE( Files.AddFile( "Mods/Empty/readme.txt", "no descriptor" ) );
    LUMEN_CHECK_HAS_VALUE( Files.AddFile( "Mods/Renamed/mod.toml", Descriptor( "Other" ) ) );
    LUMEN_CHECK_HAS_VALUE( Files.AddFile( "Mods/Typo/mod.toml", Descriptor( "Typo", "Capabilites = []\n" ) ) );
    LUMEN_CHECK_HAS_VALUE( Files.AddFile( "Mods/Path/mod.toml", Descriptor( "Path", "Entry = \"../Main\"\n" ) ) );
    LUMEN_CHECK_HAS_VALUE( Files.AddFile( "Mods/Dep/mod.toml", Descriptor( "Dep", "Dependencies = [\"a/b\"]\n" ) ) );
    LUMEN_CHECK_HAS_VALUE( Files.AddFile( "Mods/Broken/mod.toml", "Name = \n" ) );

    const auto Missing = Scripting::ReadModDescriptor( Files, Filesystem::FPath( "Mods/Empty" ) );
    LUMEN_CHECK_HAS_ERROR( Missing );
    LUMEN_CHECK_TRUE( Missing.Error().Code == Script::EScriptErrorCode::UnknownName );

    const auto Renamed = Scripting::ReadModDescriptor( Files, Filesystem::FPath( "Mods/Renamed" ) );
    LUMEN_CHECK_HAS_ERROR( Renamed );
    LUMEN_CHECK_TRUE( Contains( Renamed.Error().Message, "name of its directory" ) );

    for ( const FStringView Directory : { "Mods/Typo", "Mods/Path", "Mods/Dep", "Mods/Broken" } )
    {
        const auto Refused = Scripting::ReadModDescriptor( Files, Filesystem::FPath( Directory ) );
        LUMEN_CHECK_HAS_ERROR( Refused );
        LUMEN_CHECK_TRUE( Contains( Refused.Error().Message, "mod.toml" ) );
    }
}

LUMEN_TEST( ModDescriptor, ANameIsAFileNameAndAModuleName )
{
    LUMEN_CHECK_TRUE( Scripting::IsValidModName( "Rainbow" ) );
    LUMEN_CHECK_TRUE( Scripting::IsValidModName( "rain_bow-2" ) );
    LUMEN_CHECK_FALSE( Scripting::IsValidModName( "" ) );
    LUMEN_CHECK_FALSE( Scripting::IsValidModName( "-lead" ) );
    LUMEN_CHECK_FALSE( Scripting::IsValidModName( "a b" ) );
    LUMEN_CHECK_FALSE( Scripting::IsValidModName( "../x" ) );
    LUMEN_CHECK_FALSE( Scripting::IsValidModName( "a.b" ) );
    LUMEN_CHECK_EQ( Scripting::MakeModModuleName( "Rainbow" ), FString( "Mod.Rainbow" ) );
}

LUMEN_TEST( ModDiscovery, FindsEveryModOfEveryRootAndReportsTheUnusableOnes )
{
    Filesystem::FMemoryFileSystem Files;
    LUMEN_CHECK_HAS_VALUE( Files.AddFile( "Mods/Beta/mod.toml", Descriptor( "Beta" ) ) );
    LUMEN_CHECK_HAS_VALUE( Files.AddFile( "Mods/Alpha/mod.toml", Descriptor( "Alpha" ) ) );
    LUMEN_CHECK_HAS_VALUE( Files.AddFile( "Mods/Notes/readme.txt", "not a mod" ) );
    LUMEN_CHECK_HAS_VALUE( Files.AddFile( "Mods/Bad/mod.toml", Descriptor( "Wrong" ) ) );
    LUMEN_CHECK_HAS_VALUE( Files.AddFile( "More/Gamma/mod.toml", Descriptor( "Gamma" ) ) );
    LUMEN_CHECK_HAS_VALUE( Files.AddFile( "More/alpha/mod.toml", Descriptor( "alpha" ) ) );

    const TVector<FString> Roots{ "Mods", "Nowhere", "More" };
    const Scripting::FModDiscovery Found = Scripting::DiscoverMods( Files, Roots );

    LUMEN_CHECK_EQ( Found.Mods.size(), 3ULL );
    LUMEN_CHECK_EQ( Found.Mods[0].Descriptor.Name, FString( "Alpha" ) );
    LUMEN_CHECK_EQ( Found.Mods[1].Descriptor.Name, FString( "Beta" ) );
    LUMEN_CHECK_EQ( Found.Mods[2].Descriptor.Name, FString( "Gamma" ) );

    /** NOTE: A bad descriptor and a name already installed in an earlier root: both reported, neither fatal. */
    LUMEN_CHECK_EQ( Found.Issues.size(), 2ULL );
    LUMEN_CHECK_TRUE( Contains( Found.Issues[0].Message, "name of its directory" ) );
    LUMEN_CHECK_TRUE( Contains( Found.Issues[1].Message, "already installed" ) );
    LUMEN_CHECK_TRUE( Contains( Found.Issues[1].Message, "Mods/Alpha" ) );
}

LUMEN_TEST( ModLoadOrder, DependenciesLoadFirstWhateverTheListedOrder )
{
    const TVector<Scripting::FModDescriptor> Mods{ Mod( "Addon", { "Base" } ), Mod( "Top", { "addon", "Base" } ), Mod( "Base" ) };
    const Scripting::FModOrder Order = Scripting::OrderMods( Mods );

    LUMEN_CHECK_EQ( Order.Order.size(), 3ULL );
    LUMEN_CHECK_EQ( Order.Order[0], 2U );
    LUMEN_CHECK_EQ( Order.Order[1], 0U );
    LUMEN_CHECK_EQ( Order.Order[2], 1U );
    for ( const FString &Refusal : Order.Refusal )
    {
        LUMEN_CHECK_TRUE( Refusal.empty() );
    }
}

LUMEN_TEST( ModLoadOrder, AMissingDependencyRefusesTheModAndItsDependents )
{
    const TVector<Scripting::FModDescriptor> Mods{ Mod( "Orphan", { "Ghost" } ), Mod( "Child", { "Orphan" } ), Mod( "Fine" ) };
    const Scripting::FModOrder Order = Scripting::OrderMods( Mods );

    LUMEN_CHECK_EQ( Order.Order.size(), 1ULL );
    LUMEN_CHECK_EQ( Order.Order[0], 2U );
    LUMEN_CHECK_TRUE( Contains( Order.Refusal[0], "'Ghost'" ) );
    LUMEN_CHECK_TRUE( Contains( Order.Refusal[1], "'Orphan'" ) );
    LUMEN_CHECK_TRUE( Order.Refusal[2].empty() );
}

LUMEN_TEST( ModLoadOrder, ACycleRefusesItsMembersAndTheirDependentsButNotTheOthers )
{
    const TVector<Scripting::FModDescriptor> Mods{ Mod( "A", { "B" } ), Mod( "B", { "A" } ), Mod( "C", { "A" } ),
                                                   Mod( "Self", { "Self" } ), Mod( "Free" ) };
    const Scripting::FModOrder Order = Scripting::OrderMods( Mods );

    LUMEN_CHECK_EQ( Order.Order.size(), 1ULL );
    LUMEN_CHECK_EQ( Order.Order[0], 4U );
    for ( const USize Blocked : { 0ULL, 1ULL, 2ULL, 3ULL } )
    {
        LUMEN_CHECK_TRUE( Contains( Order.Refusal[Blocked], "dependency cycle" ) );
    }
    LUMEN_CHECK_TRUE( Contains( Order.Refusal[0], "A" ) );
    LUMEN_CHECK_TRUE( Order.Refusal[4].empty() );
}

} // namespace Lumen
