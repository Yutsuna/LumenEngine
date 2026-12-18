/**
 * @file LuaValueWriter.hpp
 * @brief Script values onto the Lua stack.
 */

#pragma once

#include <Core/CoreTypes.hpp>

#include <Lua/Boundary/LuaFailure.hpp>

#include <Script/ScriptValue.hpp>

#include <lua.hpp>

namespace Lumen
{

namespace Lua
{

    /**
     * @brief Pushes InValue.
     * @details Null is nil, a document is a table, an object or a callable of the engine is a userdata (a function of
     *          this very state goes back as itself). Raises on out-of-memory: call it only from a protected C function.
     */
    void PushValue ( lua_State *InState, const Script::FValue &InValue ) noexcept;

    /** @brief PushValue under pcall: false, with the failure in OutFailure, leaves nothing on the stack. */
    [[nodiscard]] Bool PushProtected ( lua_State *InState, const Script::FValue &InValue, FLuaFailure &OutFailure ) noexcept;

} // namespace Lua

} // namespace Lumen
