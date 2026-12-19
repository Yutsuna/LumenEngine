/**
 * @file LuaContext.cpp
 * @brief One isolated Lua environment.
 */

#include <Lua/Context/LuaContext.hpp>

#include <Lua/Api/LuaApi.hpp>
#include <Lua/Boundary/LuaErrorObject.hpp>
#include <Lua/LuaLanguage.hpp>
#include <Lua/Marshal/LuaInvoke.hpp>
#include <Lua/Marshal/LuaValueReader.hpp>
#include <Lua/Sandbox/LuaSandbox.hpp>

/**
 * Public
 */

Lumen::Lua::FLuaContext::FLuaContext ( Scripting::FScriptContextDesc InDesc, FLuaLanguage &InLanguage ) noexcept
    : Desc( std::move( InDesc ) ), Language( InLanguage ),
      State( *this, FLuaLimits{ .Instructions = Desc.InstructionBudget, .Memory = Desc.MemoryBudgetBytes } )
{
    /* */
}

/* */

Lumen::Script::TScriptResult<void> Lumen::Lua::FLuaContext::Initialize () noexcept
{
    return State.Open( OpenSandbox );
}

/* */

Lumen::Script::TScriptResult<Lumen::TVector<Lumen::Script::FValue>>
Lumen::Lua::FLuaContext::Execute ( const FStringView InSource, const FStringView InChunkName ) noexcept
{
    return Run( InSource, InChunkName, false );
}

/* */

Lumen::Script::TScriptResult<Lumen::TVector<Lumen::Script::FValue>>
Lumen::Lua::FLuaContext::Evaluate ( const FStringView InSource, const FStringView InChunkName ) noexcept
{
    return Run( InSource, InChunkName, true );
}

/* */

Lumen::Script::TScriptResult<Lumen::TVector<Lumen::Script::FValue>>
Lumen::Lua::FLuaContext::Run ( const FStringView InSource, const FStringView InChunkName, const Bool bInAsExpression ) noexcept
{
    lua_State *const Lua = State.Get();
    if ( lua_checkstack( Lua, LUA_MINSTACK ) == 0 )
    {
        return Script::MakeScriptFailure( Script::EScriptErrorCode::Unavailable, "the Lua stack is full." );
    }
    const FLuaState::FCallScope Scope( State );
    const Int32 Base = lua_gettop( Lua );

    const FString ChunkName = FString( "@" ) + FString( InChunkName );

    /**
     * INFO: Like the reference interpreter: `return <text>` when that compiles, so an expression prints its value; the
     *       statements otherwise, whose syntax error is the one reported (never the one of the wrapped text).
     */
    Int32 Loaded = LUA_ERRSYNTAX;
    if ( bInAsExpression )
    {
        const FString Wrapped = FString( "return " ) + FString( InSource );
        Loaded                = luaL_loadbufferx( Lua, Wrapped.c_str(), Wrapped.size(), ChunkName.c_str(), "t" );
        if ( Loaded != LUA_OK )
        {
            lua_settop( Lua, Base );
        }
    }
    if ( Loaded != LUA_OK )
    {
        Loaded = luaL_loadbufferx( Lua, InSource.data(), InSource.size(), ChunkName.c_str(), "t" );
    }
    if ( Loaded != LUA_OK )
    {
        Script::FScriptError Error = State.ReadFailure( Loaded );
        lua_settop( Lua, Base );
        return MakeUnexpected( std::move( Error ) );
    }

    lua_pushcfunction( Lua, HandleError );
    lua_insert( Lua, Base + 1 );
    const Int32 Status = lua_pcall( Lua, 0, LUA_MULTRET, Base + 1 );
    if ( Status != LUA_OK )
    {
        Script::FScriptError Error = State.ReadFailure( Status );
        lua_settop( Lua, Base );
        return MakeUnexpected( std::move( Error ) );
    }

    TVector<Script::FValue> Results;
    const Int32 Top = lua_gettop( Lua );
    for ( Int32 Index = Base + 2; Index <= Top; ++Index )
    {
        Script::TScriptResult<Script::FValue> Read = ReadValue( Lua, Index, EReadMode::Lenient );
        if ( not Read )
        {
            lua_settop( Lua, Base );
            return MakeUnexpected( std::move( Read.Error() ) );
        }
        Results.push_back( std::move( *Read ) );
    }
    lua_settop( Lua, Base );
    return Results;
}

/* */

Lumen::Bool Lumen::Lua::FLuaContext::HasHook ( const FStringView InName ) const noexcept
{
    return HasGlobalFunction( State, InName );
}

/* */

Lumen::Script::TScriptResult<Lumen::Script::FValue>
Lumen::Lua::FLuaContext::CallHook ( const FStringView InName, const TSpan<const Script::FValue> InArguments ) noexcept
{
    return Invoke( State, FLuaTarget::Named( InName ), InArguments );
}

/* */

Lumen::Script::TScriptResult<void> Lumen::Lua::FLuaContext::InstallApi ( TSharedRef<const Scripting::FScriptApi> InApi ) noexcept
{
    Api = InApi;
    return State.RunProtected( Lumen::Lua::InstallApi, nullptr );
}

/* */

const Lumen::Scripting::FScriptContextDesc &Lumen::Lua::FLuaContext::GetDesc () const noexcept
{
    return Desc;
}

/* */

Lumen::Filesystem::IFileSystem &Lumen::Lua::FLuaContext::GetFileSystem () const noexcept
{
    return Desc.FileSystem != nullptr ? *Desc.FileSystem : Filesystem::GetDefaultFileSystem();
}

/* */

const Lumen::Scripting::FScriptApi *Lumen::Lua::FLuaContext::GetApi () const noexcept
{
    return Api.Get();
}

/* */

void Lumen::Lua::FLuaContext::Print ( const FStringView InLine ) const noexcept
{
    if ( Desc.Output )
    {
        Desc.Output( InLine );
        return;
    }
    Language.Print( Desc.Name, InLine );
}
