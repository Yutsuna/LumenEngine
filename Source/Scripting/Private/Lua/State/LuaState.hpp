/**
 * @file LuaState.hpp
 * @brief One `lua_State` and everything that bounds it: its memory, its instructions and the way C++ enters it.
 */

#pragma once

#include <Core/CoreTypes.hpp>

#include <Core/NonCopyable.hpp>
#include <Core/NonMovable.hpp>

#include <Lua/State/LuaHost.hpp>
#include <Lua/State/LuaInstructionBudget.hpp>
#include <Lua/State/LuaMemoryBudget.hpp>

#include <Memory/SharedPtr.hpp>

#include <Script/ScriptError.hpp>

#include <lua.hpp>

namespace Lumen
{

namespace Lua
{

    class FLuaState;

    /**
     * @struct FLuaStateLink
     * @brief How a Lua function held by the engine finds its state: the state clears it before closing, so a function
     *        that outlives its state (an engine subscription, a value kept by another mod) fails instead of crashing.
     */
    struct FLuaStateLink final
    {
        FLuaState *State = nullptr;
    };

    /**
     * @struct FLuaLimits
     * @brief What a state may spend.
     */
    struct FLuaLimits final
    {
        UInt64 Instructions = 0ULL; /**< Per call into the state; zero is unlimited. */
        USize Memory        = 0ULL; /**< Bytes; zero is unlimited. */
    };

    /**
     * @class FLuaState
     * @brief Owns a `lua_State`; closing it releases everything the script holds.
     * @details Game thread only. A coroutine finds its state through the extra space of the main one (Of).
     */
    class FLuaState final : public FNonCopyable, public FNonMovable
    {
    public:

        /**
         * @class FCallScope
         * @brief One entry from C++ into the state: the outermost one gives the call its fresh budgets.
         */
        class FCallScope final : public FNonCopyable, public FNonMovable
        {
        public:

            explicit FCallScope ( FLuaState &InState ) noexcept;
            ~FCallScope () noexcept;

        private:

            FLuaState &State;
        };

        FLuaState ( ILuaHost &InHost, const FLuaLimits &InLimits ) noexcept;
        ~FLuaState () noexcept;

        /**
         * @brief Creates the state and runs InBootstrap in it (the sandbox), then arms the instruction budget.
         * @param InBootstrap A protected C function that opens the environment of the scripts.
         */
        [[nodiscard]] Script::TScriptResult<void> Open ( lua_CFunction InBootstrap ) noexcept;

        /** @brief The state a `lua_State` (the main one, or a coroutine of it) belongs to. */
        [[nodiscard]] static FLuaState &Of ( lua_State *InState ) noexcept;

        /**
         * @brief Runs InFunction( InPayload ) as a protected C function: the way every C++ to Lua call is made.
         * @details The payload is the function's only argument (a light userdata); the failure comes back as a result.
         */
        [[nodiscard]] Script::TScriptResult<void> RunProtected ( lua_CFunction InFunction, void *InPayload ) noexcept;

        /** @brief The failure a protected call ended with (InStatus), its error read from the top of the stack. */
        [[nodiscard]] Script::FScriptError ReadFailure ( Int32 InStatus ) noexcept;

        /** @brief Drops a registry reference (never raises). */
        void Release ( Int32 InReference ) noexcept;

        [[nodiscard]] lua_State *Get () const noexcept;
        [[nodiscard]] ILuaHost &GetHost () const noexcept;
        [[nodiscard]] FLuaInstructionBudget &GetInstructionBudget () noexcept;
        [[nodiscard]] const TSharedPtr<FLuaStateLink> &GetLink () const noexcept;

    private:

        ILuaHost &Host;
        FLuaMemoryBudget MemoryBudget;
        FLuaInstructionBudget InstructionBudget;
        TSharedPtr<FLuaStateLink> Link;
        UInt32 Depth     = 0U;
        lua_State *State = nullptr;
    };

} // namespace Lua

} // namespace Lumen
