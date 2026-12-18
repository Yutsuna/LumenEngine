/**
 * @file LuaErrorObject.cpp
 * @brief The error object raised into scripts, and its reading back.
 */

#include <Lua/Boundary/LuaErrorObject.hpp>

#include <Meta/Reflection.hpp>

/**
 * Private
 */

namespace
{

constexpr const Lumen::AnsiChar *ErrorMetaKey = "Lumen.Error";

constexpr Lumen::Int32 CodeSlot    = 1;
constexpr Lumen::Int32 MessageSlot = 2;

/* */

/** @brief `__tostring` of an error object: its message. */
Lumen::Int32 ErrorToString ( lua_State *const InState ) noexcept
{
    lua_rawgeti( InState, 1, MessageSlot );
    return 1;
}

/* */

/** @brief Whether the value at InIndex was made by PushErrorObject: only its metatable says so. */
Lumen::Bool IsErrorObject ( lua_State *const InState, const Lumen::Int32 InIndex ) noexcept
{
    if ( lua_type( InState, InIndex ) != LUA_TTABLE or lua_getmetatable( InState, InIndex ) == 0 )
    {
        return false;
    }
    luaL_getmetatable( InState, ErrorMetaKey );
    const Lumen::Bool bIsError = lua_rawequal( InState, -1, -2 ) != 0;
    lua_pop( InState, 2 );
    return bIsError;
}

/* */

/** @brief The code stored in the error object at InIndex; a value out of the enumeration is a runtime error. */
Lumen::Script::EScriptErrorCode CodeOf ( lua_State *const InState, const Lumen::Int32 InIndex ) noexcept
{
    lua_rawgeti( InState, InIndex, CodeSlot );
    const lua_Integer Ordinal = lua_tointeger( InState, -1 );
    lua_pop( InState, 1 );

    constexpr auto Last = static_cast<lua_Integer>( Lumen::Script::EScriptErrorCode::RuntimeError );
    return Ordinal >= 0 and Ordinal <= Last ? static_cast<Lumen::Script::EScriptErrorCode>( Ordinal )
                                            : Lumen::Script::EScriptErrorCode::RuntimeError;
}

/* */

/** @brief Pushes the text of the failure at InIndex: the message of an error object, a string, or the value described. */
void PushMessage ( lua_State *const InState, const Lumen::Int32 InIndex ) noexcept
{
    if ( IsErrorObject( InState, InIndex ) )
    {
        lua_rawgeti( InState, InIndex, MessageSlot );
    }
    else if ( lua_type( InState, InIndex ) == LUA_TSTRING )
    {
        lua_pushvalue( InState, InIndex );
    }
    else
    {
        luaL_tolstring( InState, InIndex, nullptr );
    }
}

} // namespace

/**
 * Public
 */

void Lumen::Lua::CreateErrorMetatable ( lua_State *const InState ) noexcept
{
    luaL_newmetatable( InState, ErrorMetaKey );
    lua_pushcfunction( InState, ErrorToString );
    lua_setfield( InState, -2, "__tostring" );
    lua_pop( InState, 1 );
}

/* */

void Lumen::Lua::PushErrorObject ( lua_State *const InState,
                                   const Script::EScriptErrorCode InCode,
                                   const FStringView InMessage ) noexcept
{
    lua_createtable( InState, 2, 2 );
    lua_pushinteger( InState, static_cast<lua_Integer>( InCode ) );
    lua_rawseti( InState, -2, CodeSlot );
    lua_pushlstring( InState, InMessage.data(), InMessage.size() );
    lua_rawseti( InState, -2, MessageSlot );

    const FStringView CodeName = Meta::EnumName( InCode );
    lua_pushlstring( InState, CodeName.data(), CodeName.size() );
    lua_setfield( InState, -2, "Code" );
    lua_pushlstring( InState, InMessage.data(), InMessage.size() );
    lua_setfield( InState, -2, "Message" );

    luaL_setmetatable( InState, ErrorMetaKey );
}

/* */

Lumen::Int32 Lumen::Lua::HandleError ( lua_State *const InState ) noexcept
{
    const Script::EScriptErrorCode Code =
        IsErrorObject( InState, 1 ) ? CodeOf( InState, 1 ) : Script::EScriptErrorCode::RuntimeError;

    /**
     * NOTE: The message goes on top, so that the traceback starts at the function that raised.
     */
    PushMessage( InState, 1 );
    luaL_traceback( InState, InState, lua_tostring( InState, -1 ), 1 );

    USize Length               = 0U;
    const AnsiChar *const Text = lua_tolstring( InState, -1, &Length );
    PushErrorObject( InState, Code, FStringView( Text, Length ) );
    return 1;
}

/* */

Lumen::Script::FScriptError Lumen::Lua::ReadError ( lua_State *const InState, const Int32 InIndex ) noexcept
{
    const Int32 Index = lua_absindex( InState, InIndex );
    if ( IsErrorObject( InState, Index ) )
    {
        lua_rawgeti( InState, Index, MessageSlot );

        USize Length         = 0U;
        const AnsiChar *Text = lua_type( InState, -1 ) == LUA_TSTRING ? lua_tolstring( InState, -1, &Length ) : nullptr;
        Script::FScriptError Error{
            .Code    = CodeOf( InState, Index ),
            .Message = Text != nullptr ? FString( Text, Length ) : FString( "error object without a message" ),
        };
        lua_pop( InState, 1 );
        return Error;
    }

    if ( lua_type( InState, Index ) == LUA_TSTRING )
    {
        USize Length         = 0U;
        const AnsiChar *Text = lua_tolstring( InState, Index, &Length );
        return Script::FScriptError{ .Code = Script::EScriptErrorCode::RuntimeError, .Message = FString( Text, Length ) };
    }

    return Script::FScriptError{
        .Code    = Script::EScriptErrorCode::RuntimeError,
        .Message = FString( "the script raised a " ) + lua_typename( InState, lua_type( InState, Index ) ) + " value",
    };
}
