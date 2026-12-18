/**
 * @file LuaFailure.cpp
 * @brief The failure that crosses into a script.
 */

#include <Lua/Boundary/LuaFailure.hpp>

#include <Lua/Boundary/LuaErrorObject.hpp>

#include <Maths/Scalar.hpp>

#include <cstring>

/**
 * Public
 */

void Lumen::Lua::FLuaFailure::Set ( const Script::EScriptErrorCode InCode, const FStringView InMessage ) noexcept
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

void Lumen::Lua::FLuaFailure::Set ( const Script::FScriptError &InError ) noexcept
{
    Set( InError.Code, InError.Message );
}

/* */

Lumen::Int32 Lumen::Lua::Raise ( lua_State *const InState, const FLuaFailure &InFailure ) noexcept
{
    PushErrorObject( InState, InFailure.Code, FStringView( InFailure.Text.data(), InFailure.Length ) );
    return lua_error( InState );
}
