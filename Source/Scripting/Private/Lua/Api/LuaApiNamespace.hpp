/**
 * @file LuaApiNamespace.hpp
 * @brief A namespace of the engine API (`Renderer`, `World`...), as a lazily resolved Lua table.
 */

#pragma once

#include <Core/CoreTypes.hpp>

#include <lua.hpp>

namespace Lumen
{

namespace Lua
{

    /**
     * @brief Replaces the namespace name on top of the stack by its table.
     * @details A member is resolved the first time it is read (function or event, per the topic's contract) and kept,
     *          so a topic a module registers later is reachable. A name the context may not use, or that does not
     *          exist, is an error naming it. Raises on out-of-memory only.
     */
    void PushApiNamespace ( lua_State *InState ) noexcept;

} // namespace Lua

} // namespace Lumen
