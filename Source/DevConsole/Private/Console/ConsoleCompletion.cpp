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

/** @brief Whether InText begins with InPrefix, ignoring case. */
inline Lumen::Bool StartsWithIgnoreCase ( const Lumen::FStringView InText, const Lumen::FStringView InPrefix ) noexcept
{
    return InText.size() >= InPrefix.size() and Lumen::EqualsIgnoreCase( InText.substr( 0ULL, InPrefix.size() ), InPrefix );
}

/* */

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
