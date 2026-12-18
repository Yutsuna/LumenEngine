/**
 * @file LuaApiEvent.hpp
 * @brief An event of the engine, as a Lua object.
 */

#pragma once

#include <Core/CoreTypes.hpp>

#include <lua.hpp>

namespace Lumen
{

namespace Lua
{

    /**
     * @brief Replaces the qualified name on top of the stack by the object of that event.
     * @details `{ Name = name, Subscribe = function ( Event, callback ) }`: `Subscribe` answers a subscription object
     *          (`Unsubscribe`, `IsActive`). Raises on out-of-memory only.
     */
    void PushApiEvent ( lua_State *InState ) noexcept;

} // namespace Lua

} // namespace Lumen
