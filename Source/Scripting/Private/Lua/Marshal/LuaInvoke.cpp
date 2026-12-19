/**
 * @file LuaInvoke.cpp
 * @brief Calling a Lua function from C++.
 */

#include <Lua/Marshal/LuaInvoke.hpp>

#include <Algo/ForEach.hpp>

#include <Lua/Marshal/LuaValueReader.hpp>
#include <Lua/Marshal/LuaValueWriter.hpp>

#include <format>

/**
 * Private
 */

namespace
{

/** @brief What a protected call carries into and out of its C function. */
struct FInvocation
{
    const Lumen::Lua::FLuaTarget &Target;
    Lumen::TSpan<const Lumen::Script::FValue> Arguments{};
    Lumen::Script::TScriptResult<Lumen::Script::FValue> Outcome = Lumen::Script::FValue{};
    Lumen::Bool bFound                                          = false;
};

/* */

/** @brief Pushes the function of InTarget, or nothing when there is none. */
Lumen::Bool PushTarget ( lua_State *const InState, const Lumen::Lua::FLuaTarget &InTarget ) noexcept
{
    if ( InTarget.Reference != LUA_NOREF )
    {
        lua_rawgeti( InState, LUA_REGISTRYINDEX, InTarget.Reference );
        return true;
    }

    lua_rawgeti( InState, LUA_REGISTRYINDEX, LUA_RIDX_GLOBALS );
    lua_pushlstring( InState, InTarget.Global.data(), InTarget.Global.size() );
    lua_rawget( InState, -2 );
    lua_remove( InState, -2 );
    if ( lua_isfunction( InState, -1 ) != 0 )
    {
        return true;
    }
    lua_pop( InState, 1 );
    return false;
}

/* */

/** @brief Protected C function: pushes the arguments, calls the function and reads its first result. */
Lumen::Int32 InvokeFunction ( lua_State *const InState ) noexcept
{
    auto &Invocation = *static_cast<FInvocation *>( lua_touserdata( InState, 1 ) );
    lua_settop( InState, 0 );

    Invocation.bFound = PushTarget( InState, Invocation.Target );
    if ( not Invocation.bFound )
    {
        return 0;
    }

    luaL_checkstack( InState, static_cast<Lumen::Int32>( Invocation.Arguments.size() ) + 4, "too many arguments" );
    Lumen::Algo::ForEach( Invocation.Arguments, [InState] ( const Lumen::Script::FValue &InArgument ) noexcept
    {
        Lumen::Lua::PushValue( InState, InArgument );
    } );
    lua_call( InState, static_cast<Lumen::Int32>( Invocation.Arguments.size() ), 1 );

    Invocation.Outcome = Lumen::Lua::ReadValue( InState, -1, Lumen::Lua::EReadMode::Lenient );
    lua_pop( InState, 1 );
    return 0;
}

/* */

/** @brief Protected C function: whether the global named by the target is a function. */
Lumen::Int32 FindFunction ( lua_State *const InState ) noexcept
{
    auto &Invocation  = *static_cast<FInvocation *>( lua_touserdata( InState, 1 ) );
    Invocation.bFound = PushTarget( InState, Invocation.Target );
    return 0;
}

} // namespace

/**
 * Public
 */

Lumen::Lua::FLuaTarget Lumen::Lua::FLuaTarget::Named ( const FStringView InGlobal ) noexcept
{
    return FLuaTarget{ .Global = InGlobal };
}

/* */

Lumen::Lua::FLuaTarget Lumen::Lua::FLuaTarget::Referenced ( const Int32 InReference ) noexcept
{
    return FLuaTarget{ .Reference = InReference };
}

/* */

Lumen::Bool Lumen::Lua::HasGlobalFunction ( FLuaState &InState, const FStringView InName ) noexcept
{
    const FLuaTarget Target = FLuaTarget::Named( InName );
    FInvocation Invocation{ .Target = Target };
    return InState.RunProtected( FindFunction, &Invocation ).HasValue() and Invocation.bFound;
}

/* */

Lumen::Script::TScriptResult<Lumen::Script::FValue>
Lumen::Lua::Invoke ( FLuaState &InState, const FLuaTarget &InTarget, const TSpan<const Script::FValue> InArguments ) noexcept
{
    FInvocation Invocation{ .Target = InTarget, .Arguments = InArguments };
    LUMEN_TRY( InState.RunProtected( InvokeFunction, &Invocation ) );
    if ( not Invocation.bFound )
    {
        return Script::MakeScriptFailure( Script::EScriptErrorCode::UnknownName,
                                          std::format( "the script defines no function '{}'.", InTarget.Global ) );
    }
    return std::move( Invocation.Outcome );
}
