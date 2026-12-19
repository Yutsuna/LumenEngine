/**
 * @file LuaApiFunction.cpp
 * @brief A request or a command of the engine, as a Lua function.
 */

#include <Lua/Api/LuaApiFunction.hpp>

#include <Lua/Api/LuaApiAccess.hpp>
#include <Lua/Marshal/LuaValueFunction.hpp>
#include <Lua/Marshal/LuaValueReader.hpp>

/**
 * Private
 */

namespace
{

/** @brief `function( payload )`: upvalue 1 is the qualified name. */
Lumen::Script::TScriptResult<Lumen::Script::FValue> CallTopic ( lua_State *const InState ) noexcept
{
    LUMEN_EXPECT( Api, Lumen::Lua::RequireApi( InState ) );

    Lumen::Script::FValue Payload = Lumen::Script::FValue::MakeNull();
    if ( lua_gettop( InState ) >= 1 )
    {
        LUMEN_EXPECT_INTO( Payload, Lumen::Lua::ReadValue( InState, 1, Lumen::Lua::EReadMode::Strict ) );
    }

    Lumen::Script::FCallArena Arena;
    return Api->Call( Lumen::Lua::StringAt( InState, lua_upvalueindex( 1 ) ), Payload, Arena );
}

} // namespace

/**
 * Public
 */

void Lumen::Lua::PushApiFunction ( lua_State *const InState ) noexcept
{
    lua_pushcclosure( InState, ValueFunction<CallTopic>, 1 );
}
