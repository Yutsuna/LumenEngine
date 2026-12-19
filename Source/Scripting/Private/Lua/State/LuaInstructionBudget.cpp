/**
 * @file LuaInstructionBudget.cpp
 * @brief Instruction accounting of the calls into one Lua state.
 */

#include <Lua/State/LuaInstructionBudget.hpp>

#include <Lua/Boundary/LuaFailure.hpp>
#include <Lua/State/LuaState.hpp>

#include <Maths/Scalar.hpp>

/**
 * Private
 */

namespace
{

/** INFO: The finest grain a limit is checked at: one hook call per this many instructions at most. */
constexpr Lumen::UInt64 MaxHookStep = 1000ULL;

} // namespace

/**
 * Public
 */

Lumen::Lua::FLuaInstructionBudget::FLuaInstructionBudget ( const UInt64 InLimit ) noexcept
    : Limit( InLimit ), Step( Maths::Min( InLimit, MaxHookStep ) )
{
    /* */
}

/* */

void Lumen::Lua::FLuaInstructionBudget::Arm ( lua_State *const InState ) const noexcept
{
    if ( Limit != 0ULL )
    {
        lua_sethook( InState, &FLuaInstructionBudget::CountHook, LUA_MASKCOUNT, static_cast<Int32>( Step ) );
    }
}

/* */

void Lumen::Lua::FLuaInstructionBudget::Refill () noexcept
{
    Remaining  = Limit;
    bExhausted = false;
}

/* */

Lumen::Bool Lumen::Lua::FLuaInstructionBudget::IsExhausted () const noexcept
{
    return bExhausted;
}

/**
 * Private
 */

void Lumen::Lua::FLuaInstructionBudget::CountHook ( lua_State *const InState, lua_Debug *const /** InDebug */ ) noexcept
{
    if ( FLuaState::Of( InState ).GetInstructionBudget().Spend() )
    {
        return;
    }

    FLuaFailure Failure;
    Failure.Set( Script::EScriptErrorCode::BudgetExceeded, "the instruction budget of this call is exhausted." );
    Raise( InState, Failure );
}

/* */

Lumen::Bool Lumen::Lua::FLuaInstructionBudget::Spend () noexcept
{
    if ( Remaining > Step )
    {
        Remaining -= Step;
        return true;
    }
    Remaining  = 0ULL;
    bExhausted = true;
    return false;
}
