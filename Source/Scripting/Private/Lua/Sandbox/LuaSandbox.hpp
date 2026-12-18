/**
 * @file LuaSandbox.hpp
 * @brief The environment a script runs in: a few standard libraries and the engine's own base functions.
 */

#pragma once

#include <Core/CoreTypes.hpp>

#include <lua.hpp>

namespace Lumen
{

namespace Lua
{

    /**
     * @brief Protected C function: opens the environment of a new state.
     * @details Opened: `base`, `table`, `string`, `math`, `utf8`, `coroutine`. Not opened: `io`, `os`, `package`,
     *          `debug`. Removed: `dofile`, `loadfile`, `string.dump`. Replaced: `print`, `load`, `pcall`, `xpcall` (see
     *          LuaBaseOverrides.hpp) and `require` (see LuaModules.hpp). The engine's own registry state is created
     *          here too: the error metatable, the metatables of objects and callables, the module cache.
     */
    Int32 OpenSandbox ( lua_State *InState ) noexcept;

} // namespace Lua

} // namespace Lumen
