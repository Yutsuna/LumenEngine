/**
 * @file LuaValueWriter.cpp
 * @brief Script values onto the Lua stack.
 */

#include <Lua/Marshal/LuaValueWriter.hpp>

#include <Lua/Boundary/LuaErrorObject.hpp>
#include <Lua/Marshal/LuaOpaqueBinding.hpp>

#include <Maths/Scalar.hpp>

/**
 * Private
 */

namespace
{

/** @brief Room for what pushing a value stacks, checked once per value. */
constexpr Lumen::Int32 PushRoom = 4;

/** @brief An integer node: what fits in a Lua integer stays one, the rest becomes a float. */
void PushInteger ( lua_State *const InState, const Lumen::Script::FValue &InValue ) noexcept
{
    constexpr auto Largest = static_cast<Lumen::UInt64>( Lumen::Maths::MaxValue<lua_Integer> );
    if ( InValue.Magnitude <= Largest )
    {
        const auto Integer = static_cast<lua_Integer>( InValue.Magnitude );
        lua_pushinteger( InState, InValue.bNegative ? -Integer : Integer );
        return;
    }
    const auto Real = static_cast<lua_Number>( InValue.Magnitude );
    lua_pushnumber( InState, InValue.bNegative ? -Real : Real );
}

/* */

void PushNode ( lua_State *InState, const Lumen::Script::FValue &InValue ) noexcept;

void PushArray ( lua_State *const InState, const Lumen::Script::FValue &InValue ) noexcept
{
    lua_createtable( InState, static_cast<Lumen::Int32>( InValue.Items.size() ), 0 );
    lua_Integer Position = 1;
    for ( const Lumen::Script::FValue &Item : InValue.Items )
    {
        PushNode( InState, Item );
        lua_rawseti( InState, -2, Position++ );
    }
}

/* */

void PushObjectNode ( lua_State *const InState, const Lumen::Script::FValue &InValue ) noexcept
{
    lua_createtable( InState, 0, static_cast<Lumen::Int32>( InValue.Items.size() ) );
    for ( Lumen::USize Member = 0ULL; Member < InValue.Items.size(); ++Member )
    {
        PushNode( InState, InValue.Items[Member] );
        lua_setfield( InState, -2, InValue.Keys[Member].c_str() );
    }
}

/* */

void PushNode ( lua_State *const InState, const Lumen::Script::FValue &InValue ) noexcept
{
    luaL_checkstack( InState, PushRoom, "too many values" );
    switch ( InValue.Kind )
    {
    case Lumen::Parser::EValueKind::Null:
    {
        lua_pushnil( InState );
        return;
    }
    case Lumen::Parser::EValueKind::Bool:
    {
        lua_pushboolean( InState, InValue.bBoolean ? 1 : 0 );
        return;
    }
    case Lumen::Parser::EValueKind::Integer:
    {
        PushInteger( InState, InValue );
        return;
    }
    case Lumen::Parser::EValueKind::Float:
    {
        lua_pushnumber( InState, InValue.Real );
        return;
    }
    case Lumen::Parser::EValueKind::String:
    case Lumen::Parser::EValueKind::Text:
    {
        lua_pushlstring( InState, InValue.Text.data(), InValue.Text.size() );
        return;
    }
    case Lumen::Parser::EValueKind::Array:
    {
        PushArray( InState, InValue );
        return;
    }
    case Lumen::Parser::EValueKind::Object:
    {
        PushObjectNode( InState, InValue );
        return;
    }
    case Lumen::Parser::EValueKind::Opaque:
    {
        Lumen::Lua::PushOpaque( InState, InValue.Opaque );
        return;
    }
    }
    lua_pushnil( InState );
}

/* */

/** @brief A C function that pushes the value its light userdata points to. */
Lumen::Int32 PushPayload ( lua_State *const InState ) noexcept
{
    PushNode( InState, *static_cast<const Lumen::Script::FValue *>( lua_touserdata( InState, 1 ) ) );
    return 1;
}

} // namespace

/**
 * Public
 */

void Lumen::Lua::PushValue ( lua_State *const InState, const Script::FValue &InValue ) noexcept
{
    PushNode( InState, InValue );
}

/* */

Lumen::Bool
Lumen::Lua::PushProtected ( lua_State *const InState, const Script::FValue &InValue, FLuaFailure &OutFailure ) noexcept
{
    if ( lua_checkstack( InState, PushRoom ) == 0 )
    {
        OutFailure.Set( Script::EScriptErrorCode::Unavailable, "the Lua stack is full." );
        return false;
    }
    lua_pushcfunction( InState, PushPayload );
    lua_pushlightuserdata( InState, const_cast<Script::FValue *>( &InValue ) );

    const Int32 Status = lua_pcall( InState, 1, 1, 0 );
    if ( Status == LUA_OK )
    {
        return true;
    }
    if ( Status == LUA_ERRMEM )
    {
        OutFailure.Set( Script::EScriptErrorCode::BudgetExceeded, "out of memory while handing a value to the script." );
    }
    else
    {
        OutFailure.Set( ReadError( InState, -1 ) );
    }
    lua_pop( InState, 1 );
    return false;
}
