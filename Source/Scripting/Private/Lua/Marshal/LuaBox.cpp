/**
 * @file LuaBox.cpp
 * @brief The userdata that carry engine entities into scripts.
 */

#include <Lua/Marshal/LuaBox.hpp>

#include <new>

/**
 * Public
 */

Lumen::Lua::FOpaqueBox *Lumen::Lua::FindBox ( lua_State *const InState, const Int32 InIndex ) noexcept
{
    if ( lua_type( InState, InIndex ) != LUA_TUSERDATA or lua_rawlen( InState, InIndex ) < sizeof( FOpaqueBox ) )
    {
        return nullptr;
    }
    auto *const Box = static_cast<FOpaqueBox *>( lua_touserdata( InState, InIndex ) );
    return Box->Magic == FOpaqueBox::Tag ? Box : nullptr;
}

/* */

void Lumen::Lua::PushBox ( lua_State *const InState, const TSharedPtr<Parser::IParserOpaque> &InOpaque ) noexcept
{
    void *const Memory = lua_newuserdatauv( InState, sizeof( FOpaqueBox ), 0 );
    new ( Memory ) FOpaqueBox{ .Magic = FOpaqueBox::Tag, .Opaque = InOpaque };
    lua_insert( InState, -2 );
    lua_setmetatable( InState, -2 );
}

/* */

Lumen::Int32 Lumen::Lua::CollectBox ( lua_State *const InState ) noexcept
{
    if ( FOpaqueBox *const Box = FindBox( InState, 1 ) )
    {
        Box->Opaque.Reset();
        Box->Magic = 0U;
    }
    return 0;
}
