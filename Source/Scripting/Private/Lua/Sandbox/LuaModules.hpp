/**
 * @file LuaModules.hpp
 * @brief `require`: script modules read from the search roots of the context, and nothing else.
 */

#pragma once

#include <Core/CoreTypes.hpp>

#include <lua.hpp>

namespace Lumen
{

namespace Lua
{

    /**
     * @brief The `require` of the sandbox, usable as a C function.
     * @details A name is letters, digits, `_`, `-` and `.` (a directory separator); the script is looked up as
     *          `<name>.lua` under each root of the context, in order, and loaded once per state.
     */
    Int32 Require ( lua_State *InState ) noexcept;

    /** @brief Creates the cache of the loaded modules and installs `require` as a global. Call once per state. */
    void InstallModules ( lua_State *InState ) noexcept;

} // namespace Lua

} // namespace Lumen
