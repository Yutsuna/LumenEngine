/**
 * @file LuaSandbox.hpp
 * @brief The environment a script runs in: a few standard libraries and the engine's own `print`, `load` and `require`.
 */

#pragma once

#include <Core/CoreTypes.hpp>

#include <Lua/LuaCommon.hpp>

namespace Lumen
{

namespace Lua
{

    /**
     * @brief Protected C function: creates the registry tables and opens the sandbox in the state.
     * @details Opened: `base`, `table`, `string`, `math`, `utf8`, `coroutine`. Not opened: `io`, `os`, `package`,
     *          `debug`. Removed from the base library: `dofile`, `loadfile`; `load` accepts text chunks only,
     *          `require` searches only the roots of the context, and `print` goes to the language's output.
     */
    Int32 OpenSandbox ( lua_State *InState ) noexcept;

    /**
     * @brief The `require` of the sandbox, usable as a C function.
     * @details A name is letters, digits, `_`, `-` and `.` (a directory separator); the script is looked up as
     *          `<name>.lua` under each root of the context, in order, and loaded once per state.
     */
    Int32 Require ( lua_State *InState ) noexcept;

} // namespace Lua

} // namespace Lumen
