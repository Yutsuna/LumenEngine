/**
 * @file LuaApiNamespace.cpp
 * @brief A namespace of the engine API as a Lua table.
 */

#include <Lua/Api/LuaApiNamespace.hpp>

#include <Lua/Api/LuaApiAccess.hpp>
#include <Lua/Api/LuaApiEvent.hpp>
#include <Lua/Api/LuaApiFunction.hpp>
#include <Lua/Boundary/LuaFailure.hpp>

#include <format>

/**
 * Private
 */

namespace
{

/** @brief What a member of a namespace turned out to be. */
enum class EMember : Lumen::UInt8
{
    Function,
    Event,
};

/* */

/** @brief The kind of the member InName of the namespace (upvalue 1), or why it has none. */
Lumen::Script::TScriptResult<EMember> ResolveMember ( lua_State *const InState ) noexcept
{
    LUMEN_EXPECT( Api, Lumen::Lua::RequireApi( InState ) );
    LUMEN_EXPECT( Entry, Api->Find( std::format( "{}.{}", Lumen::Lua::StringAt( InState, lua_upvalueindex( 1 ) ),
                                                 Lumen::Lua::StringAt( InState, 2 ) ) ) );
    return Entry.Codec->Contract == Lumen::Runtime::EBusContract::Event ? EMember::Event : EMember::Function;
}

/* */

/** @brief `__index` of a namespace table: upvalue 1 is the namespace, argument 2 the member. The answer is cached. */
Lumen::Int32 IndexNamespace ( lua_State *const InState ) noexcept
{
    if ( lua_type( InState, 2 ) != LUA_TSTRING )
    {
        lua_pushnil( InState );
        return 1;
    }

    const auto Member = Lumen::Lua::RunOrRaise<EMember>( InState, [InState] () noexcept
    {
        return ResolveMember( InState );
    } );

    lua_pushfstring( InState, "%s.%s", lua_tostring( InState, lua_upvalueindex( 1 ) ), lua_tostring( InState, 2 ) );
    if ( Member == EMember::Event )
    {
        Lumen::Lua::PushApiEvent( InState );
    }
    else
    {
        Lumen::Lua::PushApiFunction( InState );
    }

    lua_pushvalue( InState, 2 );
    lua_pushvalue( InState, -2 );
    lua_rawset( InState, 1 );
    return 1;
}

} // namespace

/**
 * Public
 */

void Lumen::Lua::PushApiNamespace ( lua_State *const InState ) noexcept
{
    lua_newtable( InState );
    lua_newtable( InState );
    lua_pushvalue( InState, -3 );
    lua_pushcclosure( InState, IndexNamespace, 1 );
    lua_setfield( InState, -2, "__index" );
    lua_setmetatable( InState, -2 );
    lua_remove( InState, -2 );
}
