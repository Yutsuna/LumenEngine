/**
 * @file ConsoleCompletion.cpp
 * @brief Console prefix completion.
 */

#include <Console/ConsoleCompletion.hpp>

#include <Algo/Any.hpp>
#include <Algo/ForEach.hpp>
#include <Algo/Sort.hpp>

#include <String/StringUtils.hpp>

/**
 * Private
 */

namespace
{

/** @brief Orders names by their lowercase spelling, the exact spelling breaking ties. */
inline Lumen::Bool OrderedBefore ( const Lumen::FString &InLeft, const Lumen::FString &InRight ) noexcept
{
    const Lumen::FString LeftLower  = Lumen::ToLower( InLeft );
    const Lumen::FString RightLower = Lumen::ToLower( InRight );
    return LeftLower != RightLower ? LeftLower < RightLower : InLeft < InRight;
}

} // namespace

/**
 * Public
 */

Lumen::TVector<Lumen::FString> Lumen::DevConsole::CompleteConsolePrefix ( const TSpan<const FString> InCandidates,
                                                                          const FStringView InPrefix ) noexcept
{
    TVector<FString> Matches;
    Algo::ForEach( InCandidates, [&] ( const FString &InCandidate )
    {
        const Bool bKnown = Algo::AnyOf( Matches, [&InCandidate] ( const FString &InMatch ) noexcept -> Bool
        {
            return EqualsIgnoreCase( InMatch, InCandidate );
        } );
        if ( not bKnown and StartsWithIgnoreCase( InCandidate, InPrefix ) )
        {
            Matches.push_back( InCandidate );
        }
    } );
    Algo::Sort( Matches, &OrderedBefore );
    return Matches;
}

/* */

Lumen::FString Lumen::DevConsole::FindCommonPrefix ( const TSpan<const FString> InCandidates ) noexcept
{
    if ( InCandidates.empty() )
    {
        return {};
    }

    const FStringView First = InCandidates.front();
    USize Length            = First.size();
    Algo::ForEach( InCandidates, [&Length, First] ( const FString &InCandidate ) noexcept
    {
        USize Shared = 0ULL;
        while ( Shared < Length and Shared < InCandidate.size() and ToLower( InCandidate[Shared] ) == ToLower( First[Shared] ) )
        {
            ++Shared;
        }
        Length = Shared;
    } );

    /** NOTE: 10xxxxxx bytes continue a sequence: the prefix stops before the one it would cut. */
    while ( Length > 0ULL and Length < First.size() and ( static_cast<Byte>( First[Length] ) & 0xC0U ) == 0x80U )
    {
        --Length;
    }
    return FString( First.substr( 0ULL, Length ) );
}
