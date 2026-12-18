/**
 * @file LuaFailure.inl
 * @brief RunOrRaise implementation.
 */

#pragma once

#include <Lua/Boundary/LuaFailure.hpp>

#include <type_traits>

template <typename TResult, typename TWork> TResult Lumen::Lua::RunOrRaise ( lua_State *const InState, TWork &&InWork ) noexcept
{
    static_assert( std::is_trivially_destructible_v<TResult>, "the answer outlives the scope that made it" );

    FLuaFailure Failure;
    TResult Answer{};
    Bool bSucceeded = false;
    {
        Script::TScriptResult<TResult> Result = InWork();
        bSucceeded                            = Result.HasValue();
        if ( bSucceeded )
        {
            Answer = *Result;
        }
        else
        {
            Failure.Set( Result.Error() );
        }
    }
    if ( not bSucceeded )
    {
        Raise( InState, Failure );
    }
    return Answer;
}
