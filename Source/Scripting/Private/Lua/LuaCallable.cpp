/**
 * @file LuaCallable.cpp
 * @brief A script function seen from C++.
 */

#include <Lua/LuaCallable.hpp>

#include <Lua/LuaContext.hpp>

/**
 * Private
 */

namespace
{

/** @brief Runs under pcall: references the function passed as argument 1. */
Lumen::Int32 ReferenceThunk ( lua_State *const InState ) noexcept
{
    lua_settop( InState, 1 );
    lua_pushinteger( InState, luaL_ref( InState, LUA_REGISTRYINDEX ) );
    return 1;
}

} // namespace

/**
 * Public
 */

Lumen::Lua::FLuaCallable::FLuaCallable ( TSharedPtr<FLuaContextLink> InLink, const Int32 InReference ) noexcept
    : Link( std::move( InLink ) ), Reference( InReference )
{
    /* */
}

/* */

Lumen::Lua::FLuaCallable::~FLuaCallable () noexcept
{
    if ( Link and Link->Context != nullptr )
    {
        Link->Context->Release( Reference );
    }
}

/* */

Lumen::Script::TScriptResult<Lumen::Script::FValue>
Lumen::Lua::FLuaCallable::Call ( const TSpan<const Script::FValue> InArguments ) noexcept
{
    if ( not Link or Link->Context == nullptr )
    {
        return MakeUnexpected( Script::FScriptError{ .Code    = Script::EScriptErrorCode::Unavailable,
                                                     .Message = "the script that owns this function is gone." } );
    }
    if ( bDisabled )
    {
        return MakeUnexpected(
            Script::FScriptError{ .Code    = Script::EScriptErrorCode::Unavailable,
                                  .Message = "this script function failed before and is disabled until its mod is reloaded." } );
    }

    auto Result = Link->Context->CallReference( Reference, InArguments );
    if ( not Result )
    {
        bDisabled = true;
    }
    return Result;
}

/* */

Lumen::Int32 Lumen::Lua::FLuaCallable::GetReference () const noexcept
{
    return Reference;
}

/* */

Lumen::Bool Lumen::Lua::FLuaCallable::BelongsTo ( const FLuaContext &InContext ) const noexcept
{
    return Link and Link->Context == &InContext;
}

/* */

Lumen::TSharedPtr<Lumen::Lua::FLuaCallable> Lumen::Lua::ReferenceFunction ( lua_State *const InState,
                                                                            const Int32 InIndex ) noexcept
{
    if ( lua_checkstack( InState, 3 ) == 0 )
    {
        return {};
    }
    const Int32 Absolute = lua_absindex( InState, InIndex );
    lua_pushcfunction( InState, ReferenceThunk );
    lua_pushvalue( InState, Absolute );
    if ( lua_pcall( InState, 1, 1, 0 ) != LUA_OK )
    {
        lua_pop( InState, 1 );
        return {};
    }
    const Int32 Reference = static_cast<Int32>( lua_tointeger( InState, -1 ) );
    lua_pop( InState, 1 );
    return MakeShared<FLuaCallable>( ContextOf( InState ).GetLink(), Reference );
}
