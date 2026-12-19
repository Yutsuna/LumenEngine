/**
 * @file LuaValueReader.hpp
 * @brief Lua values off the stack, as script values.
 */

#pragma once

#include <Core/CoreTypes.hpp>

#include <Script/ScriptValue.hpp>

#include <Templates/Vector.hpp>

#include <lua.hpp>

namespace Lumen
{

namespace Lua
{

    /** @brief What a value that has no script form becomes when read off the stack. */
    enum class EReadMode : UInt8
    {
        Strict,  /**< A failure: arguments the engine will interpret. */
        Lenient, /**< A string describing it: results echoed back to a person. */
    };

    /**
     * @brief Reads the Lua value at InIndex.
     * @details Nil is null, booleans and numbers keep their kind (a float with an integral value is an integer: Lua
     *          computes `3.0` where a field wants a count), a sequence is an array, a table of string keys is an
     *          object, an empty table is an empty object. Functions become callables, engine objects and callables
     *          travel as they are. Never raises, so it is safe under live C++ objects.
     */
    [[nodiscard]] Script::TScriptResult<Script::FValue>
    ReadValue ( lua_State *InState, Int32 InIndex, EReadMode InMode ) noexcept;

    /** @brief Reads the stack from InFirst to the top as call arguments (strict); a failure names the argument. */
    [[nodiscard]] Script::TScriptResult<TVector<Script::FValue>> ReadArguments ( lua_State *InState, Int32 InFirst ) noexcept;

} // namespace Lua

} // namespace Lumen
