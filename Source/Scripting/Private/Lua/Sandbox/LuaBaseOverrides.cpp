/**
 * @file LuaBaseOverrides.cpp
 * @brief The base functions the sandbox replaces.
 */

#include <Lua/Sandbox/LuaBaseOverrides.hpp>

#include <Lua/State/LuaState.hpp>

#include <String/String.hpp>

#include <Templates/Array.hpp>

/**
 * Private
 */

namespace
{

/** @brief `print`: every argument as text, tab separated, to the output of the host. */
Lumen::Int32 Print ( lua_State *const InState ) noexcept
{
    const Lumen::Int32 Count = lua_gettop( InState );
    luaL_checkstack( InState, Count + 2, "too many arguments to print" );

    /** INFO: Converted first, with no C++ object alive: a `__tostring` may raise. */
    for ( Lumen::Int32 Position = 1; Position <= Count; ++Position )
    {
        luaL_tolstring( InState, Position, nullptr );
    }

    Lumen::FString Line;
    for ( Lumen::Int32 Position = 1; Position <= Count; ++Position )
    {
        Lumen::USize Length         = 0U;
        const Lumen::AnsiChar *Text = lua_tolstring( InState, Count + Position, &Length );
        Line += Position > 1 ? "\t" : "";
        Line.append( Text, Length );
    }
    Lumen::Lua::FLuaState::Of( InState ).GetHost().Print( Line );
    return 0;
}

/* */

/** @brief `load( chunk [, name [, mode [, env]]] )`: text chunks only. */
Lumen::Int32 Load ( lua_State *const InState ) noexcept
{
    if ( lua_type( InState, 1 ) != LUA_TSTRING )
    {
        lua_pushnil( InState );
        lua_pushstring( InState, "load accepts text chunks only." );
        return 2;
    }

    Lumen::USize Length               = 0U;
    const Lumen::AnsiChar *const Text = lua_tolstring( InState, 1, &Length );
    const Lumen::AnsiChar *const Name = luaL_optstring( InState, 2, Text );
    const Lumen::Bool bHasEnvironment = lua_isnone( InState, 4 ) == 0;

    if ( luaL_loadbufferx( InState, Text, Length, Name, "t" ) != LUA_OK )
    {
        lua_pushnil( InState );
        lua_insert( InState, -2 );
        return 2;
    }
    if ( bHasEnvironment )
    {
        lua_pushvalue( InState, 4 );
        if ( lua_setupvalue( InState, -2, 1 ) == nullptr )
        {
            lua_pop( InState, 1 );
        }
    }
    return 1;
}

/* */

/** @brief What `pcall` answers once the protected function ended (also the continuation of a yield). */
Lumen::Int32 FinishProtected ( lua_State *const InState, const Lumen::Int32 InStatus, const lua_KContext InExtra ) noexcept
{
    if ( InStatus != LUA_OK and InStatus != LUA_YIELD )
    {
        if ( Lumen::Lua::FLuaState::Of( InState ).GetInstructionBudget().IsExhausted() )
        {
            return lua_error( InState );
        }
        lua_pushboolean( InState, 0 );
        lua_pushvalue( InState, -2 );
        return 2;
    }
    return lua_gettop( InState ) - static_cast<Lumen::Int32>( InExtra );
}

/* */

Lumen::Int32 ProtectedCall ( lua_State *const InState ) noexcept
{
    luaL_checkany( InState, 1 );
    lua_pushboolean( InState, 1 );
    lua_insert( InState, 1 );
    const Lumen::Int32 Status = lua_pcallk( InState, lua_gettop( InState ) - 2, LUA_MULTRET, 0, 0, FinishProtected );
    return FinishProtected( InState, Status, 0 );
}

/* */

Lumen::Int32 ProtectedCallWithHandler ( lua_State *const InState ) noexcept
{
    const Lumen::Int32 Count = lua_gettop( InState );
    luaL_checktype( InState, 2, LUA_TFUNCTION );
    lua_pushboolean( InState, 1 );
    lua_pushvalue( InState, 1 );
    lua_rotate( InState, 3, 2 );
    const Lumen::Int32 Status = lua_pcallk( InState, Count - 2, LUA_MULTRET, 2, 2, FinishProtected );
    return FinishProtected( InState, Status, 2 );
}

/* */

constexpr Lumen::TArray<luaL_Reg, 5U> Overrides{ {
    { "print", Print },
    { "load", Load },
    { "pcall", ProtectedCall },
    { "xpcall", ProtectedCallWithHandler },
    { nullptr, nullptr },
} };

} // namespace

/**
 * Public
 */

void Lumen::Lua::InstallBaseOverrides ( lua_State *const InState ) noexcept
{
    lua_pushglobaltable( InState );
    luaL_setfuncs( InState, Overrides.data(), 0 );
    lua_pop( InState, 1 );
}
