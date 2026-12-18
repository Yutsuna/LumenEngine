/**
 * @file LuaApiBinding.cpp
 * @brief The engine API as the global 'Lumen'.
 */

#include <Lua/LuaApiBinding.hpp>

#include <Algo/Any.hpp>
#include <Algo/ForEach.hpp>

#include <Engine/BusScriptCodec.hpp>

#include <Lua/LuaCallable.hpp>
#include <Lua/LuaContext.hpp>
#include <Lua/LuaSandbox.hpp>
#include <Lua/LuaThunk.hpp>
#include <Lua/LuaValue.hpp>

#include <Memory/UniquePtr.hpp>

#include <Scripting/ScriptApi.hpp>

#include <format>

/**
 * Private
 */

namespace
{

/**
 * @enum EMember
 * @brief What a member of a namespace turned out to be.
 */
enum class EMember : Lumen::UInt8
{
    Function,
    Event,
    Failed,
};

/* */

inline const Lumen::Scripting::FScriptApi *ApiOf ( lua_State *const InState ) noexcept
{
    return Lumen::Lua::ContextOf( InState ).GetApi();
}

/* */

inline Lumen::FStringView StringAt ( lua_State *const InState, const Lumen::Int32 InIndex ) noexcept
{
    Lumen::USize Length               = 0U;
    const Lumen::AnsiChar *const Text = lua_tolstring( InState, InIndex, &Length );
    return Text != nullptr ? Lumen::FStringView( Text, Length ) : Lumen::FStringView();
}

/* */

inline Lumen::Script::FScriptError NoApi () noexcept
{
    return Lumen::Script::FScriptError{ .Code    = Lumen::Script::EScriptErrorCode::Unavailable,
                                        .Message = "the script API is not installed in this context." };
}

/* */

/** @brief `Lumen.<Namespace>.<Function>( payload )`: upvalue 1 is the qualified name. */
Lumen::Script::TScriptResult<Lumen::Script::FValue> CallFunction ( lua_State *const InState ) noexcept
{
    const Lumen::Scripting::FScriptApi *const Api = ApiOf( InState );
    if ( Api == nullptr )
    {
        return Lumen::MakeUnexpected( NoApi() );
    }

    Lumen::Script::FValue Payload = Lumen::Script::FValue::MakeNull();
    if ( lua_gettop( InState ) >= 1 )
    {
        LUMEN_EXPECT( Argument, Lumen::Lua::ReadValue( InState, 1, Lumen::Lua::EReadMode::Strict ) );
        Payload = std::move( Argument );
    }

    Lumen::Script::FCallArena Arena;
    return Api->Call( StringAt( InState, lua_upvalueindex( 1 ) ), Payload, Arena );
}

/* */

/** @brief Subscribes argument 2 to the event of upvalue 1 and pushes the subscription; on failure fills OutFailure. */
Lumen::Bool SubscribeProtected ( lua_State *const InState, Lumen::Lua::FRaise &OutFailure ) noexcept
{
    const Lumen::Scripting::FScriptApi *const Api = ApiOf( InState );
    if ( Api == nullptr )
    {
        OutFailure.Set( NoApi() );
        return false;
    }
    if ( lua_type( InState, 2 ) != LUA_TFUNCTION )
    {
        OutFailure.Set( Lumen::Script::EScriptErrorCode::InvalidArguments,
                        "Subscribe expects a function: `Event:Subscribe( function )`." );
        return false;
    }
    Lumen::TSharedPtr<Lumen::Lua::FLuaCallable> Callable = Lumen::Lua::ReferenceFunction( InState, 2 );
    if ( not Callable )
    {
        OutFailure.Set( Lumen::Script::EScriptErrorCode::BudgetExceeded, "the function could not be kept: out of memory." );
        return false;
    }
    auto Result = Api->Subscribe( StringAt( InState, lua_upvalueindex( 1 ) ),
                                  Lumen::StaticCastSharedPtr<Lumen::Script::ICallable>( std::move( Callable ) ) );
    if ( not Result )
    {
        OutFailure.Set( Result.Error() );
        return false;
    }
    Lumen::TUniquePtr<Lumen::Runtime::FScriptSubscription> Subscription =
        Lumen::MakeUnique<Lumen::Runtime::FScriptSubscription>( std::move( *Result ) );
    return Lumen::Lua::PushSubscriptionProtected( InState, Subscription, OutFailure );
}

/* */

/** @brief `Event:Subscribe( function )`: upvalue 1 is the qualified name; answers a subscription. */
Lumen::Int32 Subscribe ( lua_State *const InState ) noexcept
{
    Lumen::Lua::FRaise Failure;
    Lumen::Bool bFailed = false;
    {
        bFailed = not SubscribeProtected( InState, Failure );
    }
    return bFailed ? Lumen::Lua::Raise( InState, Failure ) : 1;
}

/* */

/** @brief `Lumen.List( [namespace] )`: the names of the functions this context may use. */
Lumen::Script::TScriptResult<Lumen::Script::FValue> ListFunctions ( lua_State *const InState ) noexcept
{
    const Lumen::Scripting::FScriptApi *const Api = ApiOf( InState );
    if ( Api == nullptr )
    {
        return Lumen::MakeUnexpected( NoApi() );
    }
    Lumen::Script::FValue Names = Lumen::Script::FValue::MakeArray();
    for ( const Lumen::Scripting::FScriptApiEntry &Entry : Api->List( StringAt( InState, 1 ) ) )
    {
        Names.Items.push_back( Lumen::Script::FValue::MakeString( Entry.QualifiedName ) );
    }
    return Names;
}

/* */

/** @brief `Lumen.Describe( name )`: the schema of the payload of a function. */
Lumen::Script::TScriptResult<Lumen::Script::FValue> DescribeFunction ( lua_State *const InState ) noexcept
{
    const Lumen::Scripting::FScriptApi *const Api = ApiOf( InState );
    if ( Api == nullptr )
    {
        return Lumen::MakeUnexpected( NoApi() );
    }
    return Api->Describe( StringAt( InState, 1 ) );
}

/* */

/** @brief `__index` of a namespace table: upvalue 1 is the namespace. Members are resolved once and cached. */
Lumen::Int32 NamespaceIndex ( lua_State *const InState ) noexcept
{
    if ( lua_type( InState, 2 ) != LUA_TSTRING )
    {
        lua_pushnil( InState );
        return 1;
    }

    Lumen::Lua::FRaise Failure;
    EMember Member = EMember::Failed;
    {
        const Lumen::Scripting::FScriptApi *const Api = ApiOf( InState );
        if ( Api == nullptr )
        {
            Failure.Set( NoApi() );
        }
        else
        {
            const Lumen::FString Qualified =
                std::format( "{}.{}", StringAt( InState, lua_upvalueindex( 1 ) ), StringAt( InState, 2 ) );
            auto Entry = Api->Find( Qualified );
            if ( not Entry )
            {
                Failure.Set( Entry.Error() );
            }
            else
            {
                Member = Entry->Codec->Contract == Lumen::Runtime::EBusContract::Event ? EMember::Event : EMember::Function;
            }
        }
    }
    if ( Member == EMember::Failed )
    {
        return Lumen::Lua::Raise( InState, Failure );
    }

    lua_pushfstring( InState, "%s.%s", lua_tostring( InState, lua_upvalueindex( 1 ) ), lua_tostring( InState, 2 ) );
    if ( Member == EMember::Function )
    {
        lua_pushcclosure( InState, Lumen::Lua::ValueThunk<CallFunction>, 1 );
    }
    else
    {
        lua_createtable( InState, 0, 2 );
        lua_pushvalue( InState, -2 );
        lua_setfield( InState, -2, "Name" );
        lua_pushvalue( InState, -2 );
        lua_pushcclosure( InState, Subscribe, 1 );
        lua_setfield( InState, -2, "Subscribe" );
        lua_remove( InState, -2 );
    }

    lua_pushvalue( InState, 2 );
    lua_pushvalue( InState, -2 );
    lua_rawset( InState, 1 );
    return 1;
}

/* */

/** @brief Whether the permitted API has a function under namespace InName. */
inline Lumen::Bool HasNamespace ( const Lumen::Scripting::FScriptApi &InApi, const Lumen::FStringView InName ) noexcept
{
    return Lumen::Algo::AnyOf( InApi.ListNamespaces(), [InName] ( const Lumen::FString &InNamespace ) noexcept -> Lumen::Bool
    {
        return InNamespace == InName;
    } );
}

/* */

inline Lumen::FString DescribeNamespaces ( const Lumen::Scripting::FScriptApi &InApi )
{
    Lumen::FString Names;
    Lumen::Algo::ForEach( InApi.ListNamespaces(), [&Names] ( const Lumen::FString &InNamespace ) noexcept
    {
        if ( not Names.empty() )
        {
            Names += ", ";
        }
        Names += InNamespace;
    } );
    return Names.empty() ? Lumen::FString( "none" ) : Names;
}

/* */

/** @brief `__index` of `Lumen`: an engine namespace, else a script module of the standard library. */
Lumen::Int32 LumenIndex ( lua_State *const InState ) noexcept
{
    if ( lua_type( InState, 2 ) != LUA_TSTRING )
    {
        lua_pushnil( InState );
        return 1;
    }

    const Lumen::Scripting::FScriptApi *const Api = ApiOf( InState );
    if ( Api == nullptr )
    {
        Lumen::Lua::FRaise Failure;
        Failure.Set( NoApi() );
        return Lumen::Lua::Raise( InState, Failure );
    }

    if ( HasNamespace( *Api, StringAt( InState, 2 ) ) )
    {
        lua_newtable( InState );
        lua_newtable( InState );
        lua_pushvalue( InState, 2 );
        lua_pushcclosure( InState, NamespaceIndex, 1 );
        lua_setfield( InState, -2, "__index" );
        lua_setmetatable( InState, -2 );
    }
    else
    {
        /** Not an engine namespace: a script module of the context (the standard library). */
        lua_pushcfunction( InState, Lumen::Lua::Require );
        lua_pushvalue( InState, 2 );
        if ( lua_pcall( InState, 1, 1, 0 ) != LUA_OK )
        {
            Lumen::Lua::FRaise Failure;
            Lumen::Bool bUnknown = false;
            {
                const Lumen::Script::FScriptError Error = Lumen::Lua::ReadError( InState, -1 );
                bUnknown                                = Error.Code == Lumen::Script::EScriptErrorCode::UnknownName;
                if ( bUnknown )
                {
                    Failure.Set(
                        Lumen::Script::EScriptErrorCode::UnknownName,
                        std::format(
                            "`Lumen.{}` is neither an engine namespace this script may use (available: {}) nor a script module.",
                            StringAt( InState, 2 ), DescribeNamespaces( *Api ) ) );
                }
            }
            return bUnknown ? Lumen::Lua::Raise( InState, Failure ) : lua_error( InState );
        }
    }

    lua_pushvalue( InState, 2 );
    lua_pushvalue( InState, -2 );
    lua_rawset( InState, 1 );
    return 1;
}

/* */

constexpr Lumen::AnsiChar const *GlobalName = "Lumen";

} // namespace

/**
 * Public
 */

Lumen::Int32 Lumen::Lua::InstallApiBinding ( lua_State *const InState ) noexcept
{
    lua_newtable( InState );
    lua_newtable( InState );
    lua_pushcfunction( InState, LumenIndex );
    lua_setfield( InState, -2, "__index" );
    lua_setmetatable( InState, -2 );

    lua_pushcfunction( InState, ValueThunk<ListFunctions> );
    lua_setfield( InState, -2, "List" );
    lua_pushcfunction( InState, ValueThunk<DescribeFunction> );
    lua_setfield( InState, -2, "Describe" );

    lua_setglobal( InState, GlobalName );
    return 0;
}
