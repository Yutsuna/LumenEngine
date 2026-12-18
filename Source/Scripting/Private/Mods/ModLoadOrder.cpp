/**
 * @file ModLoadOrder.cpp
 * @brief The order mods load in, and the ones that cannot.
 */

#include <Mods/ModLoadOrder.hpp>

#include <Algo/TopologicalSort.hpp>

#include <String/StringUtils.hpp>

#include <format>

/**
 * Private
 */

namespace
{

/** @brief The names of the mods at InIndices, `A, B, C`. */
Lumen::FString JoinNames ( const Lumen::TSpan<const Lumen::Scripting::FModDescriptor> InMods,
                           const Lumen::TVector<Lumen::UInt32> &InIndices )
{
    Lumen::FString Joined;
    for ( const Lumen::UInt32 Index : InIndices )
    {
        Joined += Joined.empty() ? "" : ", ";
        Joined += InMods[Index].Name;
    }
    return Joined;
}

} // namespace

/**
 * Public
 */

Lumen::Scripting::FModOrder Lumen::Scripting::OrderMods ( const TSpan<const FModDescriptor> InMods ) noexcept
{
    const USize Count = InMods.size();
    FModOrder Result;
    Result.Refusal.resize( Count );

    /**
     * INFO: Dependencies[I] holds the indices of the mods InMods[I] needs; a name nobody has refuses the mod.
     */
    TVector<TVector<UInt32>> Dependencies( Count );
    for ( USize Mod = 0ULL; Mod < Count; ++Mod )
    {
        for ( const FString &Name : InMods[Mod].Dependencies )
        {
            Bool bFound = false;
            for ( USize Other = 0ULL; Other < Count and not bFound; ++Other )
            {
                if ( EqualsIgnoreCase( InMods[Other].Name, Name ) )
                {
                    Dependencies[Mod].push_back( static_cast<UInt32>( Other ) );
                    bFound = true;
                }
            }
            if ( not bFound and Result.Refusal[Mod].empty() )
            {
                Result.Refusal[Mod] = std::format( "depends on '{}', which is not installed.", Name );
            }
        }
    }

    /**
     * INFO: A refusal spreads to the dependents, until nothing changes.
     */
    for ( Bool bChanged = true; bChanged; )
    {
        bChanged = false;
        for ( USize Mod = 0ULL; Mod < Count; ++Mod )
        {
            if ( not Result.Refusal[Mod].empty() )
            {
                continue;
            }
            for ( const UInt32 Dependency : Dependencies[Mod] )
            {
                if ( not Result.Refusal[Dependency].empty() )
                {
                    Result.Refusal[Mod] = std::format( "depends on '{}', which cannot be loaded.", InMods[Dependency].Name );
                    bChanged            = true;
                    break;
                }
            }
        }
    }

    /**
     * INFO: A cycle blocks its members and whatever depends on them; those are refused, and the rest is sorted
     *       again, so the unrelated mods still load.
     */
    for ( ;; )
    {
        TVector<UInt32> Kept;
        TVector<UInt32> Local( Count, 0U );
        for ( USize Mod = 0ULL; Mod < Count; ++Mod )
        {
            if ( Result.Refusal[Mod].empty() )
            {
                Local[Mod] = static_cast<UInt32>( Kept.size() );
                Kept.push_back( static_cast<UInt32>( Mod ) );
            }
        }

        auto Sorted = Algo::TopologicalSort( static_cast<UInt32>( Kept.size() ),
                                             [&Kept, &Dependencies, &Local] ( const UInt32 InNode, auto &&InEmit ) noexcept
        {
            for ( const UInt32 Dependency : Dependencies[Kept[InNode]] )
            {
                InEmit( Local[Dependency] );
            }
        } );

        if ( Sorted )
        {
            for ( const UInt32 Node : *Sorted )
            {
                Result.Order.push_back( Kept[Node] );
            }
            return Result;
        }

        TVector<UInt32> Blocked;
        for ( const UInt32 Node : Sorted.Error().BlockedNodes )
        {
            Blocked.push_back( Kept[Node] );
        }
        const FString Names = JoinNames( InMods, Blocked );
        for ( const UInt32 Mod : Blocked )
        {
            Result.Refusal[Mod] = std::format( "is blocked by a dependency cycle among: {}.", Names );
        }
    }
}
