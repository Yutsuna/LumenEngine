/**
 * @file LuaOpaqueBinding.hpp
 * @brief How engine objects and callables look from Lua: their metatables and the way they are pushed.
 * @details An object is a userdata whose metatable lists the methods of its type (`object:Method( ... )`); a callable
 *          is a userdata that can be called. Both are an FOpaqueBox, and both release their share when collected.
 */

#pragma once

#include <Core/CoreTypes.hpp>

#include <Memory/SharedPtr.hpp>

#include <Parser/ParserValue.hpp>

#include <lua.hpp>

namespace Lumen
{

namespace Lua
{

    /** @brief Creates the metatable of the callables and the cache of the object metatables. Call once per state. */
    void CreateOpaqueMetatables ( lua_State *InState ) noexcept;

    /**
     * @brief Pushes the object or the callable InOpaque holds.
     * @details A function of this very state goes back as itself. Raises on out-of-memory: call it only from a
     *          protected C function.
     */
    void PushOpaque ( lua_State *InState, const TSharedPtr<Parser::IParserOpaque> &InOpaque ) noexcept;

} // namespace Lua

} // namespace Lumen
