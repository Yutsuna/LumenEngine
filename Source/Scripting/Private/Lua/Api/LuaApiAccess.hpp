/**
 * @file LuaApiAccess.hpp
 * @brief What every part of the `Lumen` binding needs to reach the engine API from inside a Lua function.
 */

#pragma once

#include <Core/CoreTypes.hpp>

#include <Script/ScriptError.hpp>

#include <Scripting/ScriptApi.hpp>

#include <String/StringView.hpp>

#include <lua.hpp>

namespace Lumen
{

namespace Lua
{

    /** @brief The API installed in the context of InState; `Unavailable` when there is none. */
    [[nodiscard]] Script::TScriptResult<const Scripting::FScriptApi *> RequireApi ( lua_State *InState ) noexcept;

    /** @brief The string at InIndex (an upvalue index works too); empty when it is not one. */
    [[nodiscard]] FStringView StringAt ( lua_State *InState, Int32 InIndex ) noexcept;

} // namespace Lua

} // namespace Lumen
