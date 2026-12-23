/**
 * @file NativeBind.cpp
 * @brief Installation of a native binding table onto a Lua table.
 */

#include <Lua/Api/NativeBind.hpp>

/**
 * Public
 */

void Lumen::Lua::InstallNativeLibrary ( lua_State *const InState,
                                        const Int32 InTableIndex,
                                        const TSpan<const FLuaNativeBinding> InFunctions,
                                        const FStringView InName ) noexcept
{
    const Int32 TableIndex = lua_absindex( InState, InTableIndex );
    lua_newtable( InState );

    Algo::ForEach( InFunctions, [InState] ( const FLuaNativeBinding &Binding )
    {
        lua_pushlstring( InState, Binding.Name.data(), Binding.Name.size() );
        lua_pushcfunction( InState, Binding.Call );
        lua_settable( InState, -3 );
    } );

    lua_pushlstring( InState, InName.data(), InName.size() );
    lua_pushvalue( InState, -2 );
    lua_settable( InState, TableIndex );
    lua_pop( InState, 1 );
}
