/**
 * @file LuaBaseOverrides.hpp
 * @brief The base functions the sandbox replaces: `print`, `load`, `pcall` and `xpcall`.
 */

#pragma once

#include <Core/CoreTypes.hpp>

#include <lua.hpp>

namespace Lumen
{

namespace Lua
{

    /**
     * @brief Replaces the base functions that need the engine's say.
     * @details `print` goes to the output of the language (the host), `load` takes text chunks only, so no precompiled
     *          code runs, and `pcall` and `xpcall` do not swallow what an exhausted instruction budget raises:
     *          otherwise `while true do pcall( function () while true do end end ) end` would catch every error the
     *          budget raises and run forever.
     */
    void InstallBaseOverrides ( lua_State *InState ) noexcept;

} // namespace Lua

} // namespace Lumen
