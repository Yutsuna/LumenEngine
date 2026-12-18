/**
 * @file ModLoadOrder.cpp
 * @brief The order mods load in, and the ones that cannot.
 */

#include <Mods/ModLoadOrder.hpp>

#include <Algo/Find.hpp>
#include <Algo/ForEach.hpp>
#include <Algo/TopologicalSort.hpp>

#include <String/StringUtils.hpp>

#include <format>

/**
 * Private
 */

namespace
{

/** @brief For every mod, the indices of the mods it depends on; one naming a mod that is not there is refused. */
inline Lumen::TVector<Lumen::TVector<Lumen::UInt32>>
ResolveDependencies ( const Lumen::TSpan<const Lumen::Scripting::FModDescriptor> InMods,
                      Lumen::TVector<Lumen::FString> &OutRefusal ) noexcept
{
    Lumen::TVector<Lumen::TVector<Lumen::UInt32>> Dependencies( InMods.size() );
    for ( Lumen::USize Mod = 0ULL; Mod < InMods.size(); ++Mod )
    {
        for ( const Lumen::FString &Name : InMods[Mod].Dependencies )
        {
            const auto Found = Lumen::Algo::FindIf( InMods.begin(), InMods.end(),
                                                    [&Name] ( const Lumen::Scripting::FModDescriptor &InMod ) noexcept
            {
                return Lumen::EqualsIgnoreCase( InMod.Name, Name );
            } );
            if ( Found == InMods.end() )
            {
                OutRefusal[Mod] = std::format( "depends on '{}', which is not installed.", Name );
                continue;
            }
            Dependencies[Mod].push_back( static_cast<Lumen::UInt32>( Found - InMods.begin() ) );
        }
    }
    return Dependencies;
}

/* */

inline Lumen::TExpected<Lumen::TVector<Lumen::UInt32>, Lumen::Algo::FTopologicalCycle>
SortByDependency ( const Lumen::TVector<Lumen::TVector<Lumen::UInt32>> &InDependencies ) noexcept
{
    return Lumen::Algo::TopologicalSort( static_cast<Lumen::UInt32>( InDependencies.size() ),
                                         [&InDependencies] ( const Lumen::UInt32 InMod, auto &&InEmit ) noexcept
    {
        Lumen::Algo::ForEach( InDependencies[InMod], InEmit );
    } );
}

} // namespace

/**
 * Public
 */

Lumen::Scripting::FModOrder Lumen::Scripting::OrderMods ( const TSpan<const FModDescriptor> InMods ) noexcept
{
    FModOrder Result;
    Result.Refusal.resize( InMods.size() );

    TVector<TVector<UInt32>> Dependencies = ResolveDependencies( InMods, Result.Refusal );
    auto Sorted                           = SortByDependency( Dependencies );
    if ( not Sorted )
    {
        /**
         * INFO: The members of a cycle and whatever depends on them are refused. No other mod depends on one of these, so
         *       that without their dependencies the second sort cannot fail.
         */
        const FString Names =
            JoinStrings( Sorted.Error().BlockedNodes, ", ", [InMods] ( const UInt32 InMod ) noexcept -> FStringView
        {
            return InMods[InMod].Name;
        } );
        for ( const UInt32 Mod : Sorted.Error().BlockedNodes )
        {
            Result.Refusal[Mod] = std::format( "is blocked by a dependency cycle among: {}.", Names );
            Dependencies[Mod].clear();
        }
        Sorted = SortByDependency( Dependencies );
    }

    /**
     * INFO: Dependencies come first, so one pass carries a refusal to every dependent.
     */
    for ( const UInt32 Mod : *Sorted )
    {
        if ( not Result.Refusal[Mod].empty() )
        {
            continue;
        }

        const TVector<UInt32> &Needed = Dependencies[Mod];
        const auto Refused = Algo::FindIf( Needed.begin(), Needed.end(), [&Result] ( const UInt32 InDependency ) noexcept
        {
            return not Result.Refusal[InDependency].empty();
        } );
        if ( Refused == Needed.end() )
        {
            Result.Order.push_back( Mod );
            continue;
        }
        Result.Refusal[Mod] = std::format( "depends on '{}', which cannot be loaded.", InMods[*Refused].Name );
    }
    return Result;
}
