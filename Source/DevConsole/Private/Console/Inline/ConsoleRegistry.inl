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
