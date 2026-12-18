/**
 * @file LuaValueFunction.hpp
 * @brief The shape of every function the backend gives to Lua when it answers a script value.
 */

#pragma once

#include <Core/CoreTypes.hpp>

#include <Script/ScriptValue.hpp>

#include <lua.hpp>

namespace Lumen
{

namespace Lua
{

    /** @brief The body of such a function: reads its arguments off the stack (never raising) and returns its answer. */
    using FValueBody = Script::TScriptResult<Script::FValue> ( * )( lua_State *InState ) noexcept;

    /**
     * @brief A C function that runs InBody and hands its value, or its failure, to Lua.
     * @details **The scope closes before anything is raised**: the body's result, and every C++ object it made, are
     *          destroyed before `lua_error` can longjmp. The answer is pushed under pcall, so even an out-of-memory
     *          while pushing it leaves nothing alive across the jump.
     */
    template <FValueBody InBody> Int32 ValueFunction ( lua_State *InState ) noexcept;

} // namespace Lua

} // namespace Lumen

#include "Inline/LuaValueFunction.inl"
