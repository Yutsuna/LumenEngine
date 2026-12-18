/**
 * @file ConsoleRegistry.inl
 * @brief Template part of the console registry.
 */

#pragma once

#include <Console/ConsoleRegistry.hpp>

/**
 * Public
 */

template <typename TCallback> void Lumen::DevConsole::FConsoleRegistry::ForEachVariable ( TCallback &&InCallback ) noexcept
{
    Variables.ForEach( InCallback );
}

/* */

template <typename TCallback> void Lumen::DevConsole::FConsoleRegistry::ForEachCommand ( TCallback &&InCallback ) noexcept
{
    Commands.ForEach( InCallback );
}

/* */

template <typename TIsAllowed, typename TCallback>
void Lumen::DevConsole::FConsoleRegistry::ForEachAllowed ( TIsAllowed &&InIsAllowed, TCallback &&InCallback ) noexcept
{
    Variables.ForEach( [&] ( const FStringView InName, const FConsoleVariable &InEntry ) noexcept
    {
        if ( InIsAllowed( InEntry.Flags ) )
        {
            InCallback( InName, InEntry );
        }
    } );
    Commands.ForEach( [&] ( const FStringView InName, const FConsoleCommand &InEntry ) noexcept
    {
        if ( InIsAllowed( InEntry.Flags ) )
        {
            InCallback( InName, InEntry );
        }
    } );
}
