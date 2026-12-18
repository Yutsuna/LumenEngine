/**
 * @file LuaApi.cpp
 * @brief The global `Lumen`.
 */

#include <Lua/Api/LuaApi.hpp>

#include <Algo/Any.hpp>
#include <Algo/ForEach.hpp>

#include <Lua/Api/LuaApiAccess.hpp>
#include <Lua/Api/LuaApiNamespace.hpp>
#include <Lua/Boundary/LuaErrorObject.hpp>
#include <Lua/Boundary/LuaFailure.hpp>
#include <Lua/Marshal/LuaValueFunction.hpp>
#include <Lua/Sandbox/LuaModules.hpp>

#include <Templates/Vector.hpp>

#include <format>

/**
 * Private
 */

namespace
{

constexpr const Lumen::AnsiChar *GlobalName = "Lumen";

/* */

/** @brief `Lumen.List( [namespace] )`: the names of the functions this context may use. */
Lumen::Script::TScriptResult<Lumen::Script::FValue> ListFunctions ( lua_State *const InState ) noexcept
{
    LUMEN_EXPECT( Api, Lumen::Lua::RequireApi( InState ) );

    const Lumen::TVector<Lumen::Scripting::FScriptApiEntry> Entries = Api->List( Lumen::Lua::StringAt( InState, 1 ) );

    Lumen::Script::FValue Names = Lumen::Script::FValue::MakeArray();
    Lumen::Algo::ForEach( Entries, [&Names] ( const Lumen::Scripting::FScriptApiEntry &InEntry ) noexcept
    {
        Names.Items.push_back( Lumen::Script::FValue::MakeString( InEntry.QualifiedName ) );
    } );
    return Names;
}

/* */

/** @brief `Lumen.Describe( name )`: the schema of the payload of a function. */
Lumen::Script::TScriptResult<Lumen::Script::FValue> DescribeFunction ( lua_State *const InState ) noexcept
{
    LUMEN_EXPECT( Api, Lumen::Lua::RequireApi( InState ) );
    return Api->Describe( Lumen::Lua::StringAt( InState, 1 ) );
}

/* */

/** @brief The namespaces the context may use, comma separated. */
Lumen::FString DescribeNamespaces ( const Lumen::Scripting::FScriptApi &InApi ) noexcept
{
    const Lumen::TVector<Lumen::FString> Namespaces = InApi.ListNamespaces();

    Lumen::FString Names;
    Lumen::Algo::ForEach( Namespaces, [&Names] ( const Lumen::FString &InNamespace ) noexcept
    {
        Names += Names.empty() ? "" : ", ";
        Names += InNamespace;
    } );
    return Names.empty() ? Lumen::FString( "none" ) : Names;
}

/* */

/** @brief Whether the context may use a namespace called InName. */
Lumen::Script::TScriptResult<Lumen::Bool> IsNamespace ( lua_State *const InState, const Lumen::FStringView InName ) noexcept
{
    LUMEN_EXPECT( Api, Lumen::Lua::RequireApi( InState ) );

    const Lumen::TVector<Lumen::FString> Namespaces = Api->ListNamespaces();
    return Lumen::Algo::AnyOf( Namespaces, [InName] ( const Lumen::FString &InNamespace ) noexcept -> Lumen::Bool
    {
        return InNamespace == InName;
    } );
}

/* */

/**
 * @brief The failure of `require` for a name that is neither a namespace nor a module, worded for `Lumen.<Name>`.
 * @details Any other failure of the module (a syntax error, an unreadable file) is not this function's to word: it
 *          answers false and the original error is raised.
 */
Lumen::Script::TScriptResult<Lumen::Bool> ExplainMissingModule ( lua_State *const InState ) noexcept
{
    if ( Lumen::Lua::ReadError( InState, -1 ).Code != Lumen::Script::EScriptErrorCode::UnknownName )
    {
        return false;
    }
    LUMEN_EXPECT( Api, Lumen::Lua::RequireApi( InState ) );
    return Lumen::Script::MakeScriptFailure(
        Lumen::Script::EScriptErrorCode::UnknownName,
        std::format( "`Lumen.{}` is neither an engine namespace this script may use (available: {}) nor a script module.",
                     Lumen::Lua::StringAt( InState, 2 ), DescribeNamespaces( *Api ) ) );
}

/* */

/** @brief `__index` of `Lumen`: an engine namespace, else a script module of the standard library. */
Lumen::Int32 IndexLumen ( lua_State *const InState ) noexcept
{
    if ( lua_type( InState, 2 ) != LUA_TSTRING )
    {
        lua_pushnil( InState );
        return 1;
    }

    const auto bNamespace = Lumen::Lua::RunOrRaise<Lumen::Bool>( InState, [InState] () noexcept
    {
        return IsNamespace( InState, Lumen::Lua::StringAt( InState, 2 ) );
    } );

    if ( bNamespace )
    {
        lua_pushvalue( InState, 2 );
        Lumen::Lua::PushApiNamespace( InState );
    }
    else
    {
        lua_pushcfunction( InState, Lumen::Lua::Require );
        lua_pushvalue( InState, 2 );
        if ( lua_pcall( InState, 1, 1, 0 ) != LUA_OK )
        {
            static_cast<void>( Lumen::Lua::RunOrRaise<Lumen::Bool>( InState, [InState] () noexcept
            {
                return ExplainMissingModule( InState );
            } ) );
            return lua_error( InState );
        }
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

Lumen::Int32 Lumen::Lua::InstallApi ( lua_State *const InState ) noexcept
{
    lua_newtable( InState );
    lua_newtable( InState );
    lua_pushcfunction( InState, IndexLumen );
    lua_setfield( InState, -2, "__index" );
    lua_setmetatable( InState, -2 );

    lua_pushcfunction( InState, ValueFunction<ListFunctions> );
    lua_setfield( InState, -2, "List" );
    lua_pushcfunction( InState, ValueFunction<DescribeFunction> );
    lua_setfield( InState, -2, "Describe" );

    lua_setglobal( InState, GlobalName );
    return 0;
}
