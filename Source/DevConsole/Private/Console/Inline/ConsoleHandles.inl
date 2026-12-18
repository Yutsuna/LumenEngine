/**
 * @file ConsoleHandles.inl
 * @brief Template part of the console handle table.
 */

#pragma once

#include <Console/ConsoleHandles.hpp>

/**
 * Public
 */

template <typename TCallback> void Lumen::DevConsole::FConsoleHandleTable::ForEach ( TCallback &&InCallback ) const noexcept
{
    Objects.ForEachAlive( [&InCallback] ( const FSlotHandle InHandle, const Script::FValue &InObject )
    {
        InCallback( MakeName( InHandle ), InObject.Opaque->GetTypeName() );
    } );
}
