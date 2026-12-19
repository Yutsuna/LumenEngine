/**
 * @file ConsoleHistoryBrowser.cpp
 * @brief Console history navigation.
 */

#include <View/ConsoleHistoryBrowser.hpp>

/**
 * Public
 */

void Lumen::DevConsole::FConsoleHistoryBrowser::Begin ( TVector<FString> InLines, FString InDraft ) noexcept
{
    Lines    = std::move( InLines );
    Position = Lines.size();
    Lines.push_back( std::move( InDraft ) );
}

/* */

void Lumen::DevConsole::FConsoleHistoryBrowser::End () noexcept
{
    Lines.clear();
    Position = 0ULL;
}

/* */

Lumen::Bool Lumen::DevConsole::FConsoleHistoryBrowser::IsBrowsing () const noexcept
{
    return not Lines.empty();
}

/* */

Lumen::TOptional<Lumen::FString> Lumen::DevConsole::FConsoleHistoryBrowser::GoBack () noexcept
{
    if ( Position == 0ULL )
    {
        return {};
    }
    --Position;
    return TOptional<FString>( Lines[Position] );
}

/* */

Lumen::TOptional<Lumen::FString> Lumen::DevConsole::FConsoleHistoryBrowser::GoForward () noexcept
{
    if ( Position + 1ULL >= Lines.size() )
    {
        return {};
    }
    ++Position;
    return TOptional<FString>( Lines[Position] );
}
