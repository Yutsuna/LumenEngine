/**
 * @file LuaContext.cpp
 * @brief One isolated Lua environment.
 */

#include <Lua/LuaContext.hpp>

#include <Algo/ForEach.hpp>

#include <Filesystem/IFileSystem.hpp>

#include <Logging/Logger.hpp>

#include <Lua/LuaApiBinding.hpp>
#include <Lua/LuaLanguage.hpp>
#include <Lua/LuaSandbox.hpp>
#include <Lua/LuaValue.hpp>

#include <Maths/Scalar.hpp>

#include <cstdlib>
#include <format>

LUMEN_LOG_DEFINE_CATEGORY( LogLuaContext, "Lua" );

/**
 * Private
 */

namespace
{

constexpr Lumen::UInt32 HashSeed    = 0x4C756D65U;
constexpr Lumen::UInt64 MaxHookStep = 1000ULL;

/** @brief The allocator of a state: realloc with a ceiling. */
void *
Allocate ( void *const InUserData, void *const InBlock, const Lumen::USize InOldSize, const Lumen::USize InNewSize ) noexcept
{
    auto &Allocator = *static_cast<Lumen::Lua::FLuaAllocator *>( InUserData );

    /** INFO: When InBlock is null, InOldSize is not a size but the type of the object being created. */
    const Lumen::USize Old = InBlock != nullptr ? InOldSize : 0ULL;
    if ( InNewSize == 0U )
    {
        std::free( InBlock );
        Allocator.Used -= Old;
        return nullptr;
    }
    if ( InNewSize > Old and Allocator.Limit != 0ULL and Allocator.Used + ( InNewSize - Old ) > Allocator.Limit )
    {
        Allocator.bExceeded = true;
        return nullptr;
    }
    void *const Grown = std::realloc( InBlock, InNewSize );
    if ( Grown == nullptr )
    {
        return nullptr;
    }
    Allocator.Used = Allocator.Used - Old + InNewSize;
    return Grown;
}

/** @brief Lua is about to abort: say why. */
Lumen::Int32 Panic ( lua_State *const InState ) noexcept
{
    const Lumen::AnsiChar *const Message = lua_tostring( InState, -1 );
    LUMEN_LOG_FATAL( LogLuaContext, "Lua panic outside any protected call: {}", Message != nullptr ? Message : "unknown" );
    return 0;
}

/** @brief Spends the instruction budget; raises when it is gone. */
void CountHook ( lua_State *const InState, lua_Debug *const ) noexcept
{
    Lumen::Lua::FLuaBudget &Budget = Lumen::Lua::ContextOf( InState ).GetBudget();
    if ( Budget.Remaining > Budget.Step )
    {
        Budget.Remaining -= Budget.Step;
        return;
    }
    Budget.Remaining  = 0ULL;
    Budget.bExhausted = true;

    Lumen::Lua::FRaise Raise;
    Raise.Set( Lumen::Script::EScriptErrorCode::BudgetExceeded, "the instruction budget of this call is exhausted." );
    Lumen::Lua::Raise( InState, Raise );
}

/** @brief What a hook or registry call carries into and out of its protected function. */
struct FCallPayload
{
    Lumen::FStringView Name;
    Lumen::Int32 Reference = LUA_NOREF;
    Lumen::TSpan<const Lumen::Script::FValue> Arguments;
    Lumen::Script::TScriptResult<Lumen::Script::FValue> Outcome = Lumen::Script::FValue{};
    Lumen::Bool bFound                                          = false;
};

/** @brief Pushes the global function Name, or nothing when there is none. Raw: a metatable on `_G` is not consulted. */
Lumen::Bool PushGlobalFunction ( lua_State *const InState, const Lumen::FStringView InName ) noexcept
{
    lua_rawgeti( InState, LUA_REGISTRYINDEX, LUA_RIDX_GLOBALS );
    lua_pushlstring( InState, InName.data(), InName.size() );
    lua_rawget( InState, -2 );
    lua_remove( InState, -2 );
    if ( lua_isfunction( InState, -1 ) != 0 )
    {
        return true;
    }
    lua_pop( InState, 1 );
    return false;
}

/** @brief Pushes the arguments, calls the function on the stack and reads its first result. */
[[nodiscard]] Lumen::Script::TScriptResult<Lumen::Script::FValue>
CallAndRead ( lua_State *const InState, const Lumen::TSpan<const Lumen::Script::FValue> InArguments ) noexcept
{
    luaL_checkstack( InState, static_cast<Lumen::Int32>( InArguments.size() ) + 4, "too many arguments" );
    Lumen::Algo::ForEach( InArguments, [InState] ( const Lumen::Script::FValue &InArgument ) noexcept
    {
        Lumen::Lua::PushValue( InState, InArgument );
    } );
    lua_call( InState, static_cast<Lumen::Int32>( InArguments.size() ), 1 );

    auto Read = Lumen::Lua::ReadValue( InState, -1, Lumen::Lua::EReadMode::Lenient );
    lua_pop( InState, 1 );
    return Read;
}

Lumen::Int32 HookThunk ( lua_State *const InState ) noexcept
{
    auto &Payload = *static_cast<FCallPayload *>( lua_touserdata( InState, 1 ) );
    lua_settop( InState, 0 );
    Payload.bFound = PushGlobalFunction( InState, Payload.Name );
    if ( not Payload.bFound )
    {
        return 0;
    }
    Payload.Outcome = CallAndRead( InState, Payload.Arguments );
    return 0;
}

Lumen::Int32 HasHookThunk ( lua_State *const InState ) noexcept
{
    auto &Payload  = *static_cast<FCallPayload *>( lua_touserdata( InState, 1 ) );
    Payload.bFound = PushGlobalFunction( InState, Payload.Name );
    return 0;
}

Lumen::Int32 ReferenceCallThunk ( lua_State *const InState ) noexcept
{
    auto &Payload = *static_cast<FCallPayload *>( lua_touserdata( InState, 1 ) );
    lua_settop( InState, 0 );
    lua_rawgeti( InState, LUA_REGISTRYINDEX, Payload.Reference );
    Payload.Outcome = CallAndRead( InState, Payload.Arguments );
    return 0;
}

} // namespace

/**
 * @class FLuaContext::FCallScope
 * @brief One entry from C++ into the state: the outermost one gives the call its fresh budgets.
 */
class Lumen::Lua::FLuaContext::FCallScope final
{
public:

    explicit FCallScope ( FLuaContext &InContext ) noexcept : Context( InContext )
    {
        if ( Context.Depth == 0U )
        {
            Context.Budget.Remaining    = Context.Budget.Limit;
            Context.Budget.bExhausted   = false;
            Context.Allocator.bExceeded = false;
        }
        ++Context.Depth;
    }

    ~FCallScope () noexcept
    {
        --Context.Depth;
    }

    FCallScope ( const FCallScope & )           = delete;
    FCallScope &operator=( const FCallScope & ) = delete;

private:

    FLuaContext &Context;
};

/**
 * Public
 */

Lumen::Lua::FLuaContext::FLuaContext ( Scripting::FScriptContextDesc InDesc, FLuaLanguage &InLanguage ) noexcept
    : Desc( std::move( InDesc ) ), Language( InLanguage ), Link( MakeShared<FLuaContextLink>() )
{
    Allocator.Limit = Desc.MemoryBudgetBytes;
    Budget.Limit    = Desc.InstructionBudget;
    Budget.Step     = Maths::Min( Budget.Limit, MaxHookStep );
}

/* */

Lumen::Lua::FLuaContext::~FLuaContext () noexcept
{
    /**
     * INFO: Cleared first: closing the state finalizes the objects and closures the script holds, and the callables
     *       other modules keep must find the context gone rather than a state half closed.
     */
    Link->Context = nullptr;
    if ( State != nullptr )
    {
        lua_close( State );
        State = nullptr;
    }
}

/* */

Lumen::Script::TScriptResult<void> Lumen::Lua::FLuaContext::Initialize () noexcept
{
#if LUA_VERSION_NUM >= 505
    State = lua_newstate( Allocate, &Allocator, HashSeed );
#else
    State = lua_newstate( Allocate, &Allocator );
#endif
    if ( State == nullptr )
    {
        return MakeUnexpected( Script::FScriptError{ .Code    = Script::EScriptErrorCode::Unavailable,
                                                     .Message = "the Lua state could not be created." } );
    }
    lua_atpanic( State, Panic );
    BindContext( State, *this );
    Link->Context = this;

    LUMEN_TRY( RunProtected( OpenSandbox, nullptr ) );
    if ( Budget.Limit != 0ULL )
    {
        lua_sethook( State, CountHook, LUA_MASKCOUNT, static_cast<Int32>( Budget.Step ) );
    }
    return {};
}

/* */

Lumen::Script::TScriptResult<Lumen::TVector<Lumen::Script::FValue>>
Lumen::Lua::FLuaContext::Execute ( const FStringView InSource, const FStringView InChunkName ) noexcept
{
    if ( lua_checkstack( State, LUA_MINSTACK ) == 0 )
    {
        return MakeUnexpected(
            Script::FScriptError{ .Code = Script::EScriptErrorCode::Unavailable, .Message = "the Lua stack is full." } );
    }
    FCallScope Scope( *this );
    const Int32 Base = lua_gettop( State );

    const FString ChunkName = FString( "@" ) + FString( InChunkName );
    const Int32 Loaded      = luaL_loadbufferx( State, InSource.data(), InSource.size(), ChunkName.c_str(), "t" );
    if ( Loaded != LUA_OK )
    {
        Script::FScriptError Error = ReadFailure( Loaded );
        lua_settop( State, Base );
        return MakeUnexpected( std::move( Error ) );
    }

    lua_pushcfunction( State, HandleError );
    lua_insert( State, Base + 1 );
    const Int32 Status = lua_pcall( State, 0, LUA_MULTRET, Base + 1 );
    if ( Status != LUA_OK )
    {
        Script::FScriptError Error = ReadFailure( Status );
        lua_settop( State, Base );
        return MakeUnexpected( std::move( Error ) );
    }

    TVector<Script::FValue> Results;
    const Int32 Top = lua_gettop( State );
    for ( Int32 Index = Base + 2; Index <= Top; ++Index )
    {
        auto Read = ReadValue( State, Index, EReadMode::Lenient );
        if ( not Read )
        {
            lua_settop( State, Base );
            return MakeUnexpected( std::move( Read.Error() ) );
        }
        Results.push_back( std::move( *Read ) );
    }
    lua_settop( State, Base );
    return Results;
}

/* */

Lumen::Bool Lumen::Lua::FLuaContext::HasHook ( const FStringView InName ) const noexcept
{
    FCallPayload Payload;
    Payload.Name = InName;

    auto &Self = const_cast<FLuaContext &>( *this );
    if ( not Self.RunProtected( HasHookThunk, &Payload ) )
    {
        return false;
    }
    return Payload.bFound;
}

/* */

Lumen::Script::TScriptResult<Lumen::Script::FValue>
Lumen::Lua::FLuaContext::CallHook ( const FStringView InName, const TSpan<const Script::FValue> InArguments ) noexcept
{
    FCallPayload Payload;
    Payload.Name      = InName;
    Payload.Arguments = InArguments;

    LUMEN_TRY( RunProtected( HookThunk, &Payload ) );
    if ( not Payload.bFound )
    {
        return MakeUnexpected( Script::FScriptError{ .Code    = Script::EScriptErrorCode::UnknownName,
                                                     .Message = std::format( "the script defines no function '{}'.", InName ) } );
    }
    return std::move( Payload.Outcome );
}

/* */

Lumen::Script::TScriptResult<void> Lumen::Lua::FLuaContext::InstallApi ( TSharedRef<const Scripting::FScriptApi> InApi ) noexcept
{
    Api = InApi;
    return RunProtected( InstallApiBinding, nullptr );
}

/* */

Lumen::Script::TScriptResult<Lumen::Script::FValue>
Lumen::Lua::FLuaContext::CallReference ( const Int32 InReference, const TSpan<const Script::FValue> InArguments ) noexcept
{
    FCallPayload Payload;
    Payload.Reference = InReference;
    Payload.Arguments = InArguments;

    LUMEN_TRY( RunProtected( ReferenceCallThunk, &Payload ) );
    return std::move( Payload.Outcome );
}

/* */

void Lumen::Lua::FLuaContext::Release ( const Int32 InReference ) noexcept
{
    if ( State != nullptr )
    {
        luaL_unref( State, LUA_REGISTRYINDEX, InReference );
    }
}

/* */

const Lumen::TSharedPtr<Lumen::Lua::FLuaContextLink> &Lumen::Lua::FLuaContext::GetLink () const noexcept
{
    return Link;
}

/* */

const Lumen::Scripting::FScriptApi *Lumen::Lua::FLuaContext::GetApi () const noexcept
{
    return Api.Get();
}

/* */

const Lumen::Scripting::FScriptContextDesc &Lumen::Lua::FLuaContext::GetDesc () const noexcept
{
    return Desc;
}

/* */

Lumen::Filesystem::IFileSystem &Lumen::Lua::FLuaContext::GetFileSystem () const noexcept
{
    return Desc.FileSystem != nullptr ? *Desc.FileSystem : Filesystem::GetDefaultFileSystem();
}

/* */

Lumen::Lua::FLuaLanguage &Lumen::Lua::FLuaContext::GetLanguage () const noexcept
{
    return Language;
}

/* */

Lumen::Lua::FLuaBudget &Lumen::Lua::FLuaContext::GetBudget () noexcept
{
    return Budget;
}

/**
 * Private
 */

Lumen::Script::TScriptResult<void> Lumen::Lua::FLuaContext::RunProtected ( lua_CFunction InFunction,
                                                                           void *const InPayload ) noexcept
{
    if ( lua_checkstack( State, LUA_MINSTACK ) == 0 )
    {
        return MakeUnexpected(
            Script::FScriptError{ .Code = Script::EScriptErrorCode::Unavailable, .Message = "the Lua stack is full." } );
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

Lumen::Script::FScriptError Lumen::Lua::FLuaContext::ReadFailure ( const Int32 InStatus ) noexcept
{
    if ( InStatus == LUA_ERRMEM )
    {
        if ( Allocator.bExceeded )
        {
            return Script::FScriptError{ .Code = Script::EScriptErrorCode::BudgetExceeded,
                                         .Message =
                                             std::format( "the memory budget of {} bytes is exhausted.", Allocator.Limit ) };
        }
        return Script::FScriptError{ .Code = Script::EScriptErrorCode::RuntimeError, .Message = "out of memory." };
    }
    Script::FScriptError Error = ReadError( State, -1 );
    if ( InStatus == LUA_ERRSYNTAX )
    {
        Error.Message = FString( "syntax error: " ) + Error.Message;
    }
    return Error;
}
