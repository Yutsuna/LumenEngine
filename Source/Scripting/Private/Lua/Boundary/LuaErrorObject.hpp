/**
 * @file LuaErrorObject.hpp
 * @brief The error as a script sees it: a table `{ [1] = code, [2] = message, Code = name, Message = text }`.
 * @details A script that catches an error with `pcall` reads `Code` and `Message` and can print it (`__tostring`).
 *          The engine reads the same object back into a `Script::FScriptError`.
 */

#pragma once

#include <Core/CoreTypes.hpp>

#include <Script/ScriptError.hpp>

#include <String/StringView.hpp>

#include <lua.hpp>

namespace Lumen
{

namespace Lua
{

    /** @brief Creates the metatable that marks the error objects. Call once per state. */
    void CreateErrorMetatable ( lua_State *InState ) noexcept;

    /** @brief Pushes the error object. Raises on out-of-memory only: call it with no C++ object alive. */
    void PushErrorObject ( lua_State *InState, Script::EScriptErrorCode InCode, FStringView InMessage ) noexcept;

    /**
     * @brief The message handler of every protected call: turns any error into an error object and adds the traceback.
     * @details Runs inside Lua at the moment of the error.
     */
    Int32 HandleError ( lua_State *InState ) noexcept;

    /** @brief Reads the error object (or the string, or the value) at InIndex. Never raises. */
    [[nodiscard]] Script::FScriptError ReadError ( lua_State *InState, Int32 InIndex ) noexcept;

} // namespace Lua

} // namespace Lumen
