/**
 * @file LuaApi.hpp
 * @brief The engine API as the global `Lumen`, generated from the script API, with no list of functions in the backend.
 */

#pragma once

#include <Core/CoreTypes.hpp>

#include <lua.hpp>

namespace Lumen
{

namespace Lua
{

    /**
     * @brief Protected C function: installs `Lumen` in the state of the context.
     * @details `Lumen.<Namespace>.<Function>( payload )` calls a request or a command, `Lumen.<Namespace>.<Event>`
     *          is an object whose `Subscribe( function )` observes the event (LuaApiNamespace.hpp). `Lumen.List` and
     *          `Lumen.Describe` explore the API; any other `Lumen.<Name>` is loaded as a script of the context's search
     *          roots (the standard library: `Lumen.Maths`).
     */
    Int32 InstallApi ( lua_State *InState ) noexcept;

} // namespace Lua

} // namespace Lumen
