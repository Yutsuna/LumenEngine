/**
 * @file ModCatalog.cpp
 * @brief The installed mods and their dependencies.
 */

#include <Mods/ModCatalog.hpp>

#include <Algo/Any.hpp>
#include <Algo/Find.hpp>
#include <Algo/ForEach.hpp>

#include <Logging/Logger.hpp>

#include <Meta/Reflection.hpp>

#include <Mods/ModDescriptorReader.hpp>

#include <String/StringUtils.hpp>

#include <format>

LUMEN_LOG_DEFINE_CATEGORY( LogModCatalog, "Mods" );

/**
 * Private
 */

namespace
{

/** @brief Works on a const catalog as on a mutable one: both overloads of Find read the same way. */
auto *FindMod ( auto &InMods, const Lumen::FStringView InName ) noexcept
{
    return Lumen::Algo::FindIf( InMods, [InName] ( const Lumen::Scripting::FModEntry &InMod ) noexcept -> Lumen::Bool
    {
        return Lumen::EqualsIgnoreCase( InMod.Descriptor.Name, InName );
    } );
}

} // namespace

/**
 * Public
 */

Lumen::Bool Lumen::Scripting::FModEntry::IsRunning () const noexcept
{
    return State == EModState::Loading or State == EModState::Loaded;
}

/* */

Lumen::Script::TScriptResult<Lumen::Scripting::IScriptContext *> Lumen::Scripting::FModEntry::RequireContext () const noexcept
{
    if ( not Instance or not Instance->Context )
    {
        return Script::MakeScriptFailure(
            Script::EScriptErrorCode::Unavailable,
            std::format( "the mod {} is not running ({}).", Descriptor.Name, Meta::EnumName( State ) ) );
    }
    return Instance->Context.Get();
}

/* */

Lumen::Scripting::FModCatalog::FModCatalog ( Filesystem::IFileSystem &InFileSystem, TVector<FString> InRoots ) noexcept
    : FileSystem( InFileSystem ), Roots( std::move( InRoots ) )
{
    /* */
}

/* */

void Lumen::Scripting::FModCatalog::Discover () noexcept
{
    FModDiscovery Found = DiscoverMods( FileSystem, Roots );
    Issues              = std::move( Found.Issues );
    Algo::ForEach( Issues, [] ( const FModDiscoveryIssue &InIssue ) noexcept
    {
        LUMEN_LOG_WARNING( LogModCatalog, "Mod '{}' ignored: {}", InIssue.Directory, InIssue.Message );
    } );

    for ( FDiscoveredMod &Mod : Found.Mods )
    {
        FModEntry *Known = Find( Mod.Descriptor.Name );
        if ( Known == nullptr )
        {
            Known = &Mods.emplace_back();
        }

        /** NOTE: A running mod keeps what it was started with: a reload reads the directory again. */
        if ( not Known->IsRunning() )
        {
            Known->Descriptor = std::move( Mod.Descriptor );
            Known->Directory  = std::move( Mod.Directory );
        }
    }
}

/* */

Lumen::Script::TScriptResult<void> Lumen::Scripting::FModCatalog::Refresh ( FModEntry &InOutMod ) const noexcept
{
    LUMEN_EXPECT_INTO( InOutMod.Descriptor, ReadModDescriptor( FileSystem, InOutMod.Directory ) );
    return {};
}

/* */

void Lumen::Scripting::FModCatalog::Clear () noexcept
{
    Mods.clear();
    Issues.clear();
}

/* */

Lumen::TSpan<Lumen::Scripting::FModEntry> Lumen::Scripting::FModCatalog::GetMods () noexcept
{
    return Mods;
}

/* */

Lumen::TSpan<const Lumen::Scripting::FModEntry> Lumen::Scripting::FModCatalog::GetMods () const noexcept
{
    return Mods;
}

/* */

Lumen::TSpan<const Lumen::Scripting::FModDiscoveryIssue> Lumen::Scripting::FModCatalog::GetIssues () const noexcept
{
    return Issues;
}

/* */

Lumen::Scripting::FModEntry *Lumen::Scripting::FModCatalog::Find ( const FStringView InName ) noexcept
{
    return FindMod( Mods, InName );
}

/* */

const Lumen::Scripting::FModEntry *Lumen::Scripting::FModCatalog::Find ( const FStringView InName ) const noexcept
{
    return FindMod( Mods, InName );
}

/* */

Lumen::Scripting::FModEntry *Lumen::Scripting::FModCatalog::FindByModule ( const FStringView InModuleName ) noexcept
{
    return InModuleName.starts_with( ModModulePrefix ) ? Find( InModuleName.substr( ModModulePrefix.size() ) ) : nullptr;
}

/* */

Lumen::Script::TScriptResult<Lumen::Scripting::FModEntry *>
Lumen::Scripting::FModCatalog::Require ( const FStringView InName ) noexcept
{
    if ( InName.empty() )
    {
        return Script::MakeScriptFailure( Script::EScriptErrorCode::InvalidArguments,
                                          "a mod name is needed: Lumen.Mod.List shows them." );
    }

    FModEntry *const Found = Find( InName );
    if ( Found == nullptr )
    {
        return Script::MakeScriptFailure( Script::EScriptErrorCode::UnknownName,
                                          std::format( "no mod named '{}': Lumen.Mod.List shows the installed ones.", InName ) );
    }
    return Found;
}

/* */

Lumen::Scripting::FModOrder Lumen::Scripting::FModCatalog::ComputeOrder () const noexcept
{
    TVector<FModDescriptor> Descriptors;
    Descriptors.reserve( Mods.size() );
    Algo::ForEach( Mods, [&Descriptors] ( const FModEntry &InMod ) noexcept
    {
        Descriptors.push_back( InMod.Descriptor );
    } );
    return OrderMods( Descriptors );
}

/* */

Lumen::TVector<Lumen::FString>
Lumen::Scripting::FModCatalog::CollectDependents ( const TSpan<const FString> InNames ) const noexcept
{
    TVector<FString> Members( InNames.begin(), InNames.end() );
    for ( USize Known = 0ULL; Known != Members.size(); )
    {
        Known = Members.size();
        Algo::ForEach( Mods, [&Members] ( const FModEntry &InMod ) noexcept
        {
            const Bool bDepends = Algo::AnyOf( InMod.Descriptor.Dependencies, [&Members] ( const FString &InNeeded ) noexcept
            {
                return ContainsModName( Members, InNeeded );
            } );
            if ( bDepends and not ContainsModName( Members, InMod.Descriptor.Name ) )
            {
                Members.push_back( InMod.Descriptor.Name );
            }
        } );
    }

    const FModOrder Order = ComputeOrder();
    TVector<FString> Ordered;
    const auto Append = [this, &Members, &Ordered] ( const USize InIndex ) noexcept
    {
        if ( ContainsModName( Members, Mods[InIndex].Descriptor.Name ) )
        {
            Ordered.push_back( Mods[InIndex].Descriptor.Name );
        }
    };
    Algo::ForEach( Order.Order, Append );
    for ( USize Index = 0ULL; Index < Mods.size(); ++Index )
    {
        if ( not Order.Refusal[Index].empty() )
        {
            Append( Index );
        }
    }
    return Ordered;
}

/* */

Lumen::Bool Lumen::Scripting::ContainsModName ( const TSpan<const FString> InNames, const FStringView InName ) noexcept
{
    return Algo::AnyOf( InNames, [InName] ( const FString &InOther ) noexcept -> Bool
    {
        return EqualsIgnoreCase( InOther, InName );
    } );
}
