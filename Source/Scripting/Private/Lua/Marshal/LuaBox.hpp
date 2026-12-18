/**
 * @file LuaBox.hpp
 * @brief The userdata through which a script holds something of the engine: an object or a callable.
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

    /**
     * @struct FOpaqueBox
     * @brief A shared engine entity held by a script; copying the userdata's value shares it.
     * @details Scripts cannot forge a userdata (no `io`, no `debug`), so the tag below only guards against reading a
     *          userdata this backend did not make.
     */
    struct FOpaqueBox final
    {
        static constexpr UInt32 Tag = 0x4C554D31U;

        UInt32 Magic = Tag;
        TSharedPtr<Parser::IParserOpaque> Opaque;
    };

    /** @brief The box at InIndex, or null when the value is not one. Never raises. */
    [[nodiscard]] FOpaqueBox *FindBox ( lua_State *InState, Int32 InIndex ) noexcept;

    /**
     * @brief Replaces the metatable on top of the stack by a box holding InOpaque, which gets that metatable.
     * @details Raises on out-of-memory: call it only from a protected C function.
     */
    void PushBox ( lua_State *InState, const TSharedPtr<Parser::IParserOpaque> &InOpaque ) noexcept;

    /** @brief `__gc` of every box: releases what it holds. */
    Int32 CollectBox ( lua_State *InState ) noexcept;

} // namespace Lua

} // namespace Lumen
