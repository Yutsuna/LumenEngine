/**
 * @file ConsoleCompletionBrowser.cpp
 * @brief Console completion cycling.
 */

#include <View/ConsoleCompletionBrowser.hpp>

/**
 * Public
 */

void Lumen::DevConsole::FConsoleCompletionBrowser::Begin ( TVector<FString> InCandidates ) noexcept
{
    Candidates = std::move( InCandidates );
    Selection  = Candidates.size();
}

/* */

void Lumen::DevConsole::FConsoleCompletionBrowser::End () noexcept
{
    Candidates.clear();
    Selection = 0ULL;
}

/* */

Lumen::Bool Lumen::DevConsole::FConsoleCompletionBrowser::IsCycling () const noexcept
{
    return not Candidates.empty();
}

/* */

Lumen::TSpan<const Lumen::FString> Lumen::DevConsole::FConsoleCompletionBrowser::GetCandidates () const noexcept
{
    return Candidates;
}

/* */

Lumen::USize Lumen::DevConsole::FConsoleCompletionBrowser::GetSelection () const noexcept
{
    return Selection;
}

/* */

Lumen::TOptional<Lumen::FString> Lumen::DevConsole::FConsoleCompletionBrowser::Step ( const Bool bInBack ) noexcept
{
    if ( Candidates.empty() )
    {
        return {};
    }

    const USize Count = Candidates.size();
    Selection         = Selection >= Count ? ( bInBack ? Count - 1ULL : 0ULL )
                                           : ( bInBack ? ( Selection + Count - 1ULL ) % Count : ( Selection + 1ULL ) % Count );
    return TOptional<FString>( Candidates[Selection] );
}
