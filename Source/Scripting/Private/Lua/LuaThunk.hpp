/**
 * @file LuaThunk.hpp
 * @brief The shape of every C function the backend gives to Lua: C++ work first, the raise last.
 */

#pragma once

#include <Core/CoreTypes.hpp>

#include <Lua/LuaCommon.hpp>
#include <Lua/LuaValue.hpp>

#include <Script/ScriptValue.hpp>

namespace Lumen
{

namespace Lua
{

    /** @brief The body of a thunk: reads its arguments off the stack (never raising) and returns what it answers. */
    using FValueBody = Script::TScriptResult<Script::FValue> ( * )( lua_State *InState ) noexcept;

    /**
     * @brief A C function that runs InBody and hands its value, or its failure, to Lua.
     * @details **The scope closes before anything is raised**: the body's result, and every C++ object it made, are
     *          destroyed before `lua_error` can longjmp. A reply is pushed under pcall, so even an out-of-memory
     *          while pushing it leaves nothing alive across the jump.
     */
    template <FValueBody InBody> Int32 ValueThunk ( lua_State *const InState ) noexcept
    {
        FRaise Error;
        Bool bFailed = false;
        {
            Script::TScriptResult<Script::FValue> Result = InBody( InState );
            if ( Result )
            {
                bFailed = not PushProtected( InState, *Result, Error );
            }
            else
            {
                Error.Set( Result.Error() );
                bFailed = true;
            }
        }
        if ( bFailed )
        {
            return Raise( InState, Error );
        }
        return 1;
    }

} // namespace Lua

} // namespace Lumen
