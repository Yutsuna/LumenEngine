/**
 * @file LuaState.cpp
 * @brief One Lua state and the way C++ enters it.
 */

#include <Lua/State/LuaState.hpp>

#include <Logging/Logger.hpp>

#include <Lua/Boundary/LuaErrorObject.hpp>

#include <format>

LUMEN_LOG_DEFINE_CATEGORY( LogLuaState, "Lua" );

/**
 * Private
 */

namespace
{

constexpr Lumen::UInt32 HashSeed = 0x4C756D65U;

/** @brief The extra space Lua reserves in front of every state: the main state's copy is inherited by its coroutines. */
inline Lumen::Lua::FLuaState **ExtraSlot ( lua_State *const InState ) noexcept
{
    return reinterpret_cast<Lumen::Lua::FLuaState **>( reinterpret_cast<Lumen::AnsiChar *>( InState ) - LUA_EXTRASPACE );
}

/* */

/** @brief Lua is about to abort: say why. */
Lumen::Int32 Panic ( lua_State *const InState ) noexcept
{
    const Lumen::AnsiChar *const Message = lua_tostring( InState, -1 );
    LUMEN_LOG_FATAL( LogLuaState, "Lua panic outside any protected call: {}", Message != nullptr ? Message : "unknown" );
    return 0;
}

/* */

Lumen::TUnexpected<Lumen::Script::FScriptError> StackIsFull () noexcept
{
    return Lumen::Script::MakeScriptFailure( Lumen::Script::EScriptErrorCode::Unavailable, "the Lua stack is full." );
}

} // namespace

/**
 * Public
 */

Lumen::Lua::FLuaState::FCallScope::FCallScope ( FLuaState &InState ) noexcept : State( InState )
{
    if ( State.Depth == 0U )
    {
        State.InstructionBudget.Refill();
        State.MemoryBudget.Rearm();
    }
    ++State.Depth;
}

/* */

Lumen::Lua::FLuaState::FCallScope::~FCallScope () noexcept
{
    --State.Depth;
}

/* */

Lumen::Lua::FLuaState::FLuaState ( ILuaHost &InHost, const FLuaLimits &InLimits ) noexcept
    : Host( InHost ), MemoryBudget( InLimits.Memory ), InstructionBudget( InLimits.Instructions ),
      Link( MakeShared<FLuaStateLink>() )
{
    /* */
}

/* */

Lumen::Lua::FLuaState::~FLuaState () noexcept
{
    /**
     * INFO: Cleared first: closing the state finalizes the objects and closures the script holds, and the functions
     *       other modules keep must find the state gone rather than a state half closed.
     */
    Link->State = nullptr;
    if ( State != nullptr )
    {
        lua_close( State );
    }
}

/* */

Lumen::Script::TScriptResult<void> Lumen::Lua::FLuaState::Open ( const lua_CFunction InBootstrap ) noexcept
{
#if LUA_VERSION_NUM >= 505
    State = lua_newstate( FLuaMemoryBudget::GetAllocator(), &MemoryBudget, HashSeed );
#else
    State = lua_newstate( FLuaMemoryBudget::GetAllocator(), &MemoryBudget );
#endif
    if ( State == nullptr )
    {
        return Script::MakeScriptFailure( Script::EScriptErrorCode::Unavailable, "the Lua state could not be created." );
    }
    lua_atpanic( State, Panic );
    *ExtraSlot( State ) = this;
    Link->State         = this;

    LUMEN_TRY( RunProtected( InBootstrap, nullptr ) );
    InstructionBudget.Arm( State );
    return {};
}

/* */

Lumen::Lua::FLuaState &Lumen::Lua::FLuaState::Of ( lua_State *const InState ) noexcept
{
    return **ExtraSlot( InState );
}

/* */

Lumen::Script::TScriptResult<void> Lumen::Lua::FLuaState::RunProtected ( const lua_CFunction InFunction,
                                                                         void *const InPayload ) noexcept
{
    if ( lua_checkstack( State, LUA_MINSTACK ) == 0 )
    {
        return StackIsFull();
    }
    FCallScope Scope( *this );
    const Int32 Base = lua_gettop( State );
    lua_pushcfunction( State, HandleError );
    lua_pushcfunction( State, InFunction );
    lua_pushlightuserdata( State, InPayload );

    const Int32 Status = lua_pcall( State, 1, 0, Base + 1 );
    if ( Status != LUA_OK )
    {
        Script::FScriptError Error = ReadFailure( Status );
        lua_settop( State, Base );
        return MakeUnexpected( std::move( Error ) );
    }
    lua_settop( State, Base );
    return {};
}

/* */

Lumen::Script::FScriptError Lumen::Lua::FLuaState::ReadFailure ( const Int32 InStatus ) noexcept
{
    if ( InStatus == LUA_ERRMEM )
    {
        return MemoryBudget.IsExceeded()
                   ? Script::FScriptError{ .Code    = Script::EScriptErrorCode::BudgetExceeded,
                                           .Message = std::format( "the memory budget of {} bytes is exhausted.",
                                                                   MemoryBudget.GetLimit() ) }
                   : Script::FScriptError{ .Code = Script::EScriptErrorCode::RuntimeError, .Message = "out of memory." };
    }
    Script::FScriptError Error = ReadError( State, -1 );
    if ( InStatus == LUA_ERRSYNTAX )
    {
        Error.Message = FString( "syntax error: " ) + Error.Message;
    }
    return Error;
}

/* */

void Lumen::Lua::FLuaState::Release ( const Int32 InReference ) noexcept
{
    if ( State != nullptr )
    {
        luaL_unref( State, LUA_REGISTRYINDEX, InReference );
    }
}

/* */

lua_State *Lumen::Lua::FLuaState::Get () const noexcept
{
    return State;
}

/* */

Lumen::Lua::ILuaHost &Lumen::Lua::FLuaState::GetHost () const noexcept
{
    return Host;
}

/* */

Lumen::Lua::FLuaInstructionBudget &Lumen::Lua::FLuaState::GetInstructionBudget () noexcept
{
    return InstructionBudget;
}

/* */

const Lumen::TSharedPtr<Lumen::Lua::FLuaStateLink> &Lumen::Lua::FLuaState::GetLink () const noexcept
{
    return Link;
}
