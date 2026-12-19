/**
 * @file LuaInstructionBudget.hpp
 * @brief The instructions one call into a state may run: a count hook spends it, and raises when it is gone.
 */

#pragma once

#include <Core/CoreTypes.hpp>

#include <lua.hpp>

namespace Lumen
{

namespace Lua
{

    /**
     * @class FLuaInstructionBudget
     * @brief Instruction accounting of the calls into one state.
     * @details The outermost call into the state refills it (FLuaState::FCallScope). Once it is exhausted, the
     *          replaced `pcall` and `xpcall` re-raise instead of swallowing, so a script cannot loop on the error.
     */
    class FLuaInstructionBudget final
    {
    public:

        /** @param InLimit Instructions per call; zero is unlimited. */
        explicit FLuaInstructionBudget ( UInt64 InLimit ) noexcept;

        /** @brief Installs the count hook on InState when there is a limit. */
        void Arm ( lua_State *InState ) const noexcept;

        /** @brief Gives a new call its whole budget back. */
        void Refill () noexcept;

        [[nodiscard]] Bool IsExhausted () const noexcept;

    private:

        /** @brief The count hook: spends one step, raises when the budget is gone. */
        static void CountHook ( lua_State *InState, lua_Debug *InDebug ) noexcept;

        /** @brief Spends one step; false once the budget is gone. */
        [[nodiscard]] Bool Spend () noexcept;

        UInt64 Limit     = 0ULL; /**< Zero is unlimited. */
        UInt64 Remaining = 0ULL;
        UInt64 Step      = 0ULL; /**< Instructions between two hook calls. */
        Bool bExhausted  = false;
    };

} // namespace Lua

} // namespace Lumen
