/**
 * @file LuaApiEvent.cpp
 * @brief An event of the engine, as a Lua object.
 */

#include <Lua/Api/LuaApiEvent.hpp>

#include <Lua/Api/LuaApiAccess.hpp>
#include <Lua/Api/LuaSubscription.hpp>
#include <Lua/Marshal/LuaFunction.hpp>
#include <Lua/Marshal/LuaValueFunction.hpp>

/**
 * Private
 */

namespace
{

/** @brief `Event:Subscribe( function )`: upvalue 1 is the qualified name. */
Lumen::Script::TScriptResult<Lumen::Script::FValue> Subscribe ( lua_State *const InState ) noexcept
{
    LUMEN_EXPECT( Api, Lumen::Lua::RequireApi( InState ) );
    if ( lua_type( InState, 2 ) != LUA_TFUNCTION )
    {
        return Lumen::Script::MakeScriptFailure( Lumen::Script::EScriptErrorCode::InvalidArguments,
                                                 "Subscribe expects a function: `Event:Subscribe( function )`." );
    }

    Lumen::TSharedPtr<Lumen::Lua::FLuaFunction> Callback = Lumen::Lua::FLuaFunction::Capture( InState, 2 );
    if ( not Callback )
    {
        return Lumen::Script::MakeScriptFailure( Lumen::Script::EScriptErrorCode::BudgetExceeded,
                                                 "the function could not be kept: out of memory." );
    }

    LUMEN_EXPECT( Subscription, Api->Subscribe( Lumen::Lua::StringAt( InState, lua_upvalueindex( 1 ) ),
                                                Lumen::StaticCastSharedPtr<Lumen::Script::ICallable>( std::move( Callback ) ) ) );
    return Lumen::Script::MakeObjectValue( Lumen::Lua::FLuaSubscription{
        .Held = Lumen::MakeShared<Lumen::Runtime::FScriptSubscription>( std::move( Subscription ) ) } );
}

} // namespace

/**
 * Public
 */

void Lumen::Lua::PushApiEvent ( lua_State *const InState ) noexcept
{
    lua_createtable( InState, 0, 2 );
    lua_pushvalue( InState, -2 );
    lua_setfield( InState, -2, "Name" );
    lua_pushvalue( InState, -2 );
    lua_pushcclosure( InState, ValueFunction<Subscribe>, 1 );
    lua_setfield( InState, -2, "Subscribe" );
    lua_remove( InState, -2 );
}
