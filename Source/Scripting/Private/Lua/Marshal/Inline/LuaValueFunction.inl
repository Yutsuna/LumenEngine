/**
 * @file LuaValueFunction.inl
 * @brief ValueFunction implementation.
 */

#pragma once

#include <Lua/Boundary/LuaFailure.hpp>
#include <Lua/Marshal/LuaValueFunction.hpp>
#include <Lua/Marshal/LuaValueWriter.hpp>

template <Lumen::Lua::FValueBody InBody> Lumen::Int32 Lumen::Lua::ValueFunction ( lua_State *const InState ) noexcept
{
    FLuaFailure Failure;
    Bool bFailed = false;
    {
        Script::TScriptResult<Script::FValue> Result = InBody( InState );
        bFailed                                      = not Result.HasValue();
        if ( bFailed )
        {
            Failure.Set( Result.Error() );
        }
        else
        {
            bFailed = not PushProtected( InState, *Result, Failure );
        }
    }
    return bFailed ? Raise( InState, Failure ) : 1;
}
