/**
 * @file LuaApiFunction.hpp
 * @brief A request or a command of the engine, as a Lua function.
 */

#pragma once

#include <Core/CoreTypes.hpp>

#include <lua.hpp>

namespace Lumen
{

namespace Lua
{

    /**
     * @brief Replaces the qualified name on top of the stack by the function that calls that topic.
     * @details `function( payload )`: the payload is read strictly and marshaled by the topic's codec; a refusal, an
     *          unknown name or a bad payload is a Lua error. Raises on out-of-memory only.
     */
    void PushApiFunction ( lua_State *InState ) noexcept;

} // namespace Lua

} // namespace Lumen
