/**
 * @file LuaSandbox.cpp
 * @brief The environment a script runs in.
 */

#include <Lua/Sandbox/LuaSandbox.hpp>

#include <Algo/ForEach.hpp>

#include <Lua/Boundary/LuaErrorObject.hpp>
#include <Lua/Marshal/LuaOpaqueBinding.hpp>
#include <Lua/Sandbox/LuaBaseOverrides.hpp>
#include <Lua/Sandbox/LuaModules.hpp>

#include <Templates/Array.hpp>

/**
 * Private
 */

namespace
{

/** @brief A standard library the scripts may use. */
struct FLibrary
{
    const Lumen::AnsiChar *Name;
    lua_CFunction Open;
};

constexpr Lumen::TArray<FLibrary, 6U> Libraries{ {
    { LUA_GNAME, luaopen_base },
    { LUA_TABLIBNAME, luaopen_table },
    { LUA_STRLIBNAME, luaopen_string },
    { LUA_MATHLIBNAME, luaopen_math },
    { LUA_UTF8LIBNAME, luaopen_utf8 },
    { LUA_COLIBNAME, luaopen_coroutine },
} };

/** @brief Base functions that reach the machine: they are not part of the sandbox. */
constexpr Lumen::TArray<const Lumen::AnsiChar *, 2U> RemovedGlobals{ { "dofile", "loadfile" } };

} // namespace

/**
 * Public
 */

Lumen::Int32 Lumen::Lua::OpenSandbox ( lua_State *const InState ) noexcept
{
    CreateErrorMetatable( InState );
    CreateOpaqueMetatables( InState );

    Algo::ForEach( Libraries, [InState] ( const FLibrary &InLibrary ) noexcept
    {
        luaL_requiref( InState, InLibrary.Name, InLibrary.Open, 1 );
        lua_pop( InState, 1 );
    } );

    Algo::ForEach( RemovedGlobals, [InState] ( const AnsiChar *const InName ) noexcept
    {
        lua_pushnil( InState );
        lua_setglobal( InState, InName );
    } );

    /**
     * INFO: Compiled chunks are bytecode the VM does not verify.
     */
    lua_getglobal( InState, LUA_STRLIBNAME );
    lua_pushnil( InState );
    lua_setfield( InState, -2, "dump" );
    lua_pop( InState, 1 );

    InstallBaseOverrides( InState );
    InstallModules( InState );
    return 0;
}
