/**
 * @file LuaCommon.cpp
 * @brief The error object raised into scripts, and the lookup of a state's context.
 */

#include <Lua/LuaCommon.hpp>

#include <Maths/Scalar.hpp>

#include <Meta/Reflection.hpp>

#include <cstring>

/**
 * Private
 */

namespace
{

/** @brief The extra space Lua reserves in front of every state: the main state's copy is inherited by its coroutines. */
inline Lumen::Lua::FLuaContext **ExtraSlot ( lua_State *const InState ) noexcept
{
    return reinterpret_cast<Lumen::Lua::FLuaContext **>( reinterpret_cast<Lumen::AnsiChar *>( InState ) - LUA_EXTRASPACE );
}

/* */

/** @brief Pushes `{ [1] = code, [2] = message, Code = name, Message = text }` with the error metatable. */
void PushErrorObject ( lua_State *const InState,
                       const Lumen::Script::EScriptErrorCode InCode,
                       const Lumen::AnsiChar *const InMessage,
                       const Lumen::USize InLength ) noexcept
{
    lua_createtable( InState, 2, 2 );
    lua_pushinteger( InState, static_cast<lua_Integer>( InCode ) );
    lua_rawseti( InState, -2, 1 );
    lua_pushlstring( InState, InMessage, InLength );
    lua_rawseti( InState, -2, 2 );

    const Lumen::FStringView CodeName = Lumen::Meta::EnumName( InCode );
    lua_pushlstring( InState, CodeName.data(), CodeName.size() );
    lua_setfield( InState, -2, "Code" );
    lua_pushlstring( InState, InMessage, InLength );
    lua_setfield( InState, -2, "Message" );

    luaL_setmetatable( InState, Lumen::Lua::ErrorMetaKey );
}

/* */

/** @brief `__tostring` of an error object: its message. */
Lumen::Int32 ErrorToString ( lua_State *const InState ) noexcept
{
    lua_rawgeti( InState, 1, 2 );
    return 1;
}

/* */

/** @brief Whether the table at InIndex has the shape of an error object. */
Lumen::Bool IsErrorObject ( lua_State *const InState, const Lumen::Int32 InIndex ) noexcept
{
    if ( lua_type( InState, InIndex ) != LUA_TTABLE )
    {
        return false;
    }
    const Lumen::Int32 Index = lua_absindex( InState, InIndex );
    lua_rawgeti( InState, Index, 1 );
    lua_rawgeti( InState, Index, 2 );
    const Lumen::Bool bIsError = lua_isinteger( InState, -2 ) != 0 and lua_type( InState, -1 ) == LUA_TSTRING;
    lua_pop( InState, 2 );
    return bIsError;
}

} // namespace

/**
 * Public
 */

void Lumen::Lua::FRaise::Set ( const Script::EScriptErrorCode InCode, const FStringView InMessage ) noexcept
{
    Code              = InCode;
    const USize Count = Maths::Min( InMessage.size(), Text.size() );
    Length            = Count;
    if ( Count > 0ULL )
    {
        std::memcpy( Text.data(), InMessage.data(), Count );
    }
}

/* */

void Lumen::Lua::FRaise::Set ( const Script::FScriptError &InError ) noexcept
{
    Set( InError.Code, InError.Message );
}

/* */

Lumen::Lua::FLuaContext &Lumen::Lua::ContextOf ( lua_State *const InState ) noexcept
{
    return **ExtraSlot( InState );
}

/* */

void Lumen::Lua::BindContext ( lua_State *const InState, FLuaContext &InContext ) noexcept
{
    *ExtraSlot( InState ) = &InContext;
}

/* */

Lumen::Int32 Lumen::Lua::Raise ( lua_State *const InState, const FRaise &InError ) noexcept
{
    PushErrorObject( InState, InError.Code, InError.Text.data(), InError.Length );
    return lua_error( InState );
}

/* */

void Lumen::Lua::CreateRegistryTables ( lua_State *const InState ) noexcept
{
    luaL_newmetatable( InState, ErrorMetaKey );
    lua_pushcfunction( InState, ErrorToString );
    lua_setfield( InState, -2, "__tostring" );
    lua_pop( InState, 1 );

    lua_newtable( InState );
    lua_setfield( InState, LUA_REGISTRYINDEX, LoadedModulesKey );
    lua_newtable( InState );
    lua_setfield( InState, LUA_REGISTRYINDEX, ObjectTypesKey );
}

/* */

Lumen::Int32 Lumen::Lua::HandleError ( lua_State *const InState ) noexcept
{
    Script::EScriptErrorCode Code = Script::EScriptErrorCode::RuntimeError;
    if ( IsErrorObject( InState, 1 ) )
    {
        lua_rawgeti( InState, 1, 1 );
        const lua_Integer Ordinal = lua_tointeger( InState, -1 );
        lua_pop( InState, 1 );
        if ( Ordinal >= 0 and Ordinal <= static_cast<lua_Integer>( Script::EScriptErrorCode::RuntimeError ) )
        {
            Code = static_cast<Script::EScriptErrorCode>( Ordinal );
        }
        lua_rawgeti( InState, 1, 2 );
    }
    else if ( lua_type( InState, 1 ) == LUA_TSTRING )
    {
        lua_pushvalue( InState, 1 );
    }
    else
    {
        luaL_tolstring( InState, 1, nullptr );
    }

    /**
     * NOTE: Message on top: the traceback starts at the function that raised.
     */
    Lumen::USize Length               = 0U;
    const Lumen::AnsiChar *const Text = luaL_tolstring( InState, -1, &Length );
    luaL_traceback( InState, InState, Text, 1 );

    Lumen::USize FullLength           = 0U;
    const Lumen::AnsiChar *const Full = lua_tolstring( InState, -1, &FullLength );
    PushErrorObject( InState, Code, Full, FullLength );
    return 1;
}

/* */

Lumen::Script::FScriptError Lumen::Lua::ReadError ( lua_State *const InState, const Int32 InIndex ) noexcept
{
    Script::FScriptError Error;
    const Int32 Index = lua_absindex( InState, InIndex );

    if ( lua_type( InState, Index ) == LUA_TTABLE )
    {
        lua_rawgeti( InState, Index, 1 );

        const lua_Integer Ordinal = lua_tointeger( InState, -1 );
        lua_pop( InState, 1 );
        if ( Ordinal >= 0 and Ordinal <= static_cast<lua_Integer>( Script::EScriptErrorCode::RuntimeError ) )
        {
            Error.Code = static_cast<Script::EScriptErrorCode>( Ordinal );
        }

        lua_rawgeti( InState, Index, 2 );

        USize Length         = 0U;
        const AnsiChar *Text = lua_type( InState, -1 ) == LUA_TSTRING ? lua_tolstring( InState, -1, &Length ) : nullptr;
        Error.Message        = Text != nullptr ? FString( Text, Length ) : FString( "error object without a message" );

        lua_pop( InState, 1 );
    }
    else if ( lua_type( InState, Index ) == LUA_TSTRING )
    {
        USize Length         = 0U;
        const AnsiChar *Text = lua_tolstring( InState, Index, &Length );
        Error.Message        = FString( Text, Length );
    }
    else
    {
        Error.Message = FString( "the script raised a " ) + lua_typename( InState, lua_type( InState, Index ) ) + " value";
    }
    return Error;
}
