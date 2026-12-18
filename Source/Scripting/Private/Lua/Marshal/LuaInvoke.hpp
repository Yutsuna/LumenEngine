/**
 * @file LuaInvoke.hpp
 * @brief Calling a Lua function from C++: hooks of the environment and functions the engine holds.
 */

#pragma once

#include <Core/CoreTypes.hpp>

#include <Lua/State/LuaState.hpp>

#include <Memory/Span.hpp>

#include <Script/ScriptValue.hpp>

#include <String/StringView.hpp>

namespace Lumen
{

namespace Lua
{

    /**
     * @struct FLuaTarget
     * @brief Where the function to call is: a global of the environment, or a registry reference.
     */
    struct FLuaTarget final
    {
        FStringView Global{};
        Int32 Reference = LUA_NOREF;

        [[nodiscard]] static FLuaTarget Named ( FStringView InGlobal ) noexcept;
        [[nodiscard]] static FLuaTarget Referenced ( Int32 InReference ) noexcept;
    };

    /** @brief Whether the environment defines a function named InName. Raw: a metatable on `_G` is not consulted. */
    [[nodiscard]] Bool HasGlobalFunction ( FLuaState &InState, FStringView InName ) noexcept;

    /**
     * @brief Calls the function at InTarget under the call budgets of the state; its first result comes back.
     * @return `UnknownName` when a named function is not defined. A failure inside the function is the failure of the call.
     */
    [[nodiscard]] Script::TScriptResult<Script::FValue>
    Invoke ( FLuaState &InState, const FLuaTarget &InTarget, TSpan<const Script::FValue> InArguments ) noexcept;

} // namespace Lua

} // namespace Lumen
