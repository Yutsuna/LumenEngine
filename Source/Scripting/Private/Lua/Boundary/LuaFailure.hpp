/**
 * @file LuaFailure.hpp
 * @brief The failure that crosses into a script, and the discipline that makes the crossing safe.
 * @details **The longjmp rule.** Lua reports an error with a longjmp, which must never cross a C++ frame that holds an
 *          object with a destructor. The whole backend keeps that true with three disciplines, each owned by one
 *          place:
 *          - a function Lua calls does its C++ work in an inner scope that returns a value, closes, and only then
 *            raises: RunOrRaise (here) for a trivial answer, ValueFunction (`Marshal/`) for a script value;
 *          - everything that can raise from C++ code (pushing a value, creating a userdata, taking a registry
 *            reference) runs as a C function under `lua_pcall`: FLuaState::RunProtected (`State/`);
 *          - the code that reads a value off the stack uses only calls that cannot raise: FLuaValueReader.
 */

#pragma once

#include <Core/CoreTypes.hpp>

#include <Script/ScriptError.hpp>

#include <String/StringView.hpp>

#include <Templates/Array.hpp>

#include <lua.hpp>

namespace Lumen
{

namespace Lua
{

    /**
     * @struct FLuaFailure
     * @brief An error ready to be raised: trivially destructible, so it can live across the point of the raise.
     */
    struct FLuaFailure final
    {
        Script::EScriptErrorCode Code = Script::EScriptErrorCode::RuntimeError;
        USize Length                  = 0ULL;
        TArray<AnsiChar, 480U> Text{};

        /** @brief Copies InMessage, truncated to what fits. */
        void Set ( Script::EScriptErrorCode InCode, FStringView InMessage ) noexcept;
        void Set ( const Script::FScriptError &InError ) noexcept;
    };

    /**
     * @brief Pushes the error object of InFailure and raises it; never returns.
     * @details The int is Lua's own, so a function can `return Raise( ... )`.
     */
    Int32 Raise ( lua_State *InState, const FLuaFailure &InFailure ) noexcept;

    /**
     * @brief Runs InWork, then raises its failure once the work's scope is closed.
     * @tparam TResult What the work answers on success: trivially destructible, since it outlives the scope.
     * @param InWork Returns a `Script::TScriptResult<TResult>`; every C++ object it creates dies before the raise.
     */
    template <typename TResult, typename TWork> [[nodiscard]] TResult RunOrRaise ( lua_State *InState, TWork &&InWork ) noexcept;

} // namespace Lua

} // namespace Lumen

#include "Inline/LuaFailure.inl"
