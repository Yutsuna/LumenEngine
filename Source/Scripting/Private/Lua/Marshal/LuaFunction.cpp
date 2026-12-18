/**
 * @file LuaFunction.cpp
 * @brief A script function seen from C++.
 */

#include <Lua/Marshal/LuaFunction.hpp>

#include <Lua/Marshal/LuaInvoke.hpp>

/**
 * Private
 */

namespace
{

/** @brief Runs under pcall: references the function passed as argument 1. */
Lumen::Int32 ReferenceFunction ( lua_State *const InState ) noexcept
{
    lua_settop( InState, 1 );
    lua_pushinteger( InState, luaL_ref( InState, LUA_REGISTRYINDEX ) );
    return 1;
}

} // namespace

/**
 * Public
 */

Lumen::Lua::FLuaFunction::FLuaFunction ( TSharedPtr<FLuaStateLink> InLink, const Int32 InReference ) noexcept
    : Link( std::move( InLink ) ), Reference( InReference )
{
    /* */
}

/* */

Lumen::Lua::FLuaFunction::~FLuaFunction () noexcept
{
    if ( Link and Link->State != nullptr )
    {
        Link->State->Release( Reference );
    }
}

/* */

Lumen::TSharedPtr<Lumen::Lua::FLuaFunction> Lumen::Lua::FLuaFunction::Capture ( lua_State *const InState,
                                                                                const Int32 InIndex ) noexcept
{
    if ( lua_checkstack( InState, 3 ) == 0 )
    {
        return {};
    }
    const Int32 Absolute = lua_absindex( InState, InIndex );
    lua_pushcfunction( InState, ReferenceFunction );
    lua_pushvalue( InState, Absolute );
    if ( lua_pcall( InState, 1, 1, 0 ) != LUA_OK )
    {
        lua_pop( InState, 1 );
        return {};
    }
    const auto Reference = static_cast<Int32>( lua_tointeger( InState, -1 ) );
    lua_pop( InState, 1 );
    return MakeShared<FLuaFunction>( FLuaState::Of( InState ).GetLink(), Reference );
}

/* */

Lumen::Script::TScriptResult<Lumen::Script::FValue>
Lumen::Lua::FLuaFunction::Call ( const TSpan<const Script::FValue> InArguments ) noexcept
{
    if ( not Link or Link->State == nullptr )
    {
        return Script::MakeScriptFailure( Script::EScriptErrorCode::Unavailable, "the script that owns this function is gone." );
    }
    if ( bDisabled )
    {
        return Script::MakeScriptFailure( Script::EScriptErrorCode::Unavailable,
                                          "this script function failed before and is disabled until its mod is reloaded." );
    }

    Script::TScriptResult<Script::FValue> Result = Invoke( *Link->State, FLuaTarget::Referenced( Reference ), InArguments );
    bDisabled                                    = not Result.HasValue();
    return Result;
}

/* */

Lumen::Int32 Lumen::Lua::FLuaFunction::GetReference () const noexcept
{
    return Reference;
}

/* */

Lumen::Bool Lumen::Lua::FLuaFunction::BelongsTo ( const FLuaState &InState ) const noexcept
{
    return Link and Link->State == &InState;
}
