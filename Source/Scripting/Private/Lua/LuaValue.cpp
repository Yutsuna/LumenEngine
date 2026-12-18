/**
 * @file LuaValue.cpp
 * @brief The conversion between script values and Lua values.
 */

#include <Lua/LuaValue.hpp>

#include <Algo/ForEach.hpp>

#include <Lua/LuaCallable.hpp>
#include <Lua/LuaContext.hpp>
#include <Lua/LuaThunk.hpp>

#include <Maths/Scalar.hpp>

#include <String/StringUtils.hpp>

#include <Templates/Vector.hpp>

#include <cmath>
#include <format>
#include <limits>
#include <memory>
#include <new>

/**
 * Private
 */

namespace
{

constexpr Lumen::Int32 MaxNesting = 64;

/**
 * @struct FLuaReader
 * @brief State of one ReadValue: where it is in the value, for the diagnostics.
 */
struct FLuaReader
{
    lua_State *State = nullptr;
    Lumen::Lua::EReadMode Mode;
    Lumen::TVector<Lumen::FString> Path;
};

/* */

Lumen::FString PathText ( const FLuaReader &InReader )
{
    Lumen::FString Text;
    Lumen::Algo::ForEach( InReader.Path, [&Text] ( const Lumen::FString &InPart ) noexcept
    {
        if ( not Text.empty() and ( InPart.empty() or InPart.front() != '[' ) )
        {
            Text += '.';
        }
        Text += InPart;
    } );
    return Text;
}

/* */

Lumen::Script::TScriptResult<Lumen::Script::FValue>
Unreadable ( const FLuaReader &InReader, const Lumen::Script::EScriptErrorCode InCode, const Lumen::FString &InReason )
{
    if ( InReader.Mode == Lumen::Lua::EReadMode::Lenient )
    {
        return Lumen::Script::FValue::MakeString( "<" + InReason + ">" );
    }
    const Lumen::FString Where = PathText( InReader );
    return Lumen::MakeUnexpected( Lumen::Script::FScriptError{
        .Code = InCode, .Message = Where.empty() ? InReason : Lumen::FString( Where + ": " + InReason ) } );
}

/* */

Lumen::Script::TScriptResult<Lumen::Script::FValue>
ReadAt ( FLuaReader &InReader, Lumen::Int32 InIndex, Lumen::Int32 InDepth ) noexcept;

Lumen::Script::TScriptResult<Lumen::Script::FValue> ReadNumber ( lua_State *const InState, const Lumen::Int32 InIndex ) noexcept
{
    if ( lua_isinteger( InState, InIndex ) != 0 )
    {
        const lua_Integer Integer   = lua_tointeger( InState, InIndex );
        const Lumen::Bool bNegative = Integer < 0;
        return Lumen::Script::FValue::MakeInteger(
            bNegative ? 0ULL - static_cast<Lumen::UInt64>( Integer ) : static_cast<Lumen::UInt64>( Integer ), bNegative );
    }

    const lua_Number Real = lua_tonumber( InState, InIndex );
    if ( Lumen::Maths::IsFinite( Real ) and std::floor( Real ) == Real and Lumen::Maths::Abs( Real ) < 9.0e18 )
    {
        const Lumen::Bool bNegative = Real < 0.0;
        return Lumen::Script::FValue::MakeInteger( static_cast<Lumen::UInt64>( Lumen::Maths::Abs( Real ) ), bNegative );
    }
    return Lumen::Script::FValue::MakeFloat( Real );
}

/* */

Lumen::Script::TScriptResult<Lumen::Script::FValue>
ReadTable ( FLuaReader &InReader, const Lumen::Int32 InIndex, const Lumen::Int32 InDepth ) noexcept
{
    lua_State *const State = InReader.State;
    if ( lua_checkstack( State, 4 ) == 0 )
    {
        return Unreadable( InReader, Lumen::Script::EScriptErrorCode::TypeMismatch, "the table is nested too deep" );
    }

    /** First pass: what keys the table has. */
    Lumen::USize Count       = 0ULL;
    lua_Integer HighestIndex = 0;
    Lumen::Bool bAllIntegers = true;
    Lumen::Bool bAllStrings  = true;
    lua_pushnil( State );
    while ( lua_next( State, InIndex ) != 0 )
    {
        ++Count;
        if ( lua_isinteger( State, -2 ) != 0 and lua_type( State, -2 ) == LUA_TNUMBER )
        {
            const lua_Integer Key = lua_tointeger( State, -2 );
            HighestIndex          = Lumen::Maths::Max( HighestIndex, Key );
            bAllStrings           = false;
            if ( Key < 1 )
            {
                bAllIntegers = false;
            }
        }
        else if ( lua_type( State, -2 ) == LUA_TSTRING )
        {
            bAllIntegers = false;
        }
        else
        {
            bAllIntegers = false;
            bAllStrings  = false;
        }
        lua_pop( State, 1 );
    }

    if ( Count == 0ULL )
    {
        return Lumen::Script::FValue::MakeObject();
    }
    if ( bAllIntegers and static_cast<Lumen::USize>( HighestIndex ) == Count )
    {
        Lumen::Script::FValue Array = Lumen::Script::FValue::MakeArray();
        for ( lua_Integer Position = 1; Position <= HighestIndex; ++Position )
        {
            lua_rawgeti( State, InIndex, Position );
            InReader.Path.push_back( "[" + Lumen::ToString( static_cast<Lumen::Int64>( Position ) ) + "]" );
            auto Item = ReadAt( InReader, lua_gettop( State ), InDepth + 1 );
            InReader.Path.pop_back();
            lua_pop( State, 1 );
            if ( not Item )
            {
                return Item;
            }
            Array.Items.push_back( std::move( *Item ) );
        }
        return Array;
    }
    if ( not bAllStrings )
    {
        return Unreadable( InReader, Lumen::Script::EScriptErrorCode::TypeMismatch,
                           "a table mixes array and string keys, or has a key that is neither" );
    }

    Lumen::Script::FValue Object = Lumen::Script::FValue::MakeObject();
    lua_pushnil( State );
    while ( lua_next( State, InIndex ) != 0 )
    {
        Lumen::USize KeyLength         = 0U;
        const Lumen::AnsiChar *KeyText = lua_tolstring( State, -2, &KeyLength );
        InReader.Path.emplace_back( KeyText, KeyLength );
        auto Member = ReadAt( InReader, lua_gettop( State ), InDepth + 1 );
        if ( not Member )
        {
            InReader.Path.pop_back();
            lua_pop( State, 2 );
            return Member;
        }
        Object.Append( Lumen::FString( KeyText, KeyLength ), std::move( *Member ) );
        InReader.Path.pop_back();
        lua_pop( State, 1 );
    }
    return Object;
}

/* */

Lumen::Script::TScriptResult<Lumen::Script::FValue>
ReadAt ( FLuaReader &InReader, const Lumen::Int32 InIndex, const Lumen::Int32 InDepth ) noexcept
{
    lua_State *const State   = InReader.State;
    const Lumen::Int32 Index = lua_absindex( State, InIndex );
    if ( InDepth > MaxNesting )
    {
        return Unreadable( InReader, Lumen::Script::EScriptErrorCode::TypeMismatch,
                           "the value is nested too deep or refers to itself" );
    }

    switch ( lua_type( State, Index ) )
    {
    case LUA_TNIL:
    {
        return Lumen::Script::FValue::MakeNull();
    }
    case LUA_TBOOLEAN:
    {
        return Lumen::Script::FValue::MakeBool( lua_toboolean( State, Index ) != 0 );
    }
    case LUA_TNUMBER:
    {
        return ReadNumber( State, Index );
    }
    case LUA_TSTRING:
    {
        Lumen::USize Length         = 0U;
        const Lumen::AnsiChar *Text = lua_tolstring( State, Index, &Length );
        return Lumen::Script::FValue::MakeString( Lumen::FString( Text, Length ) );
    }
    case LUA_TTABLE:
    {
        return ReadTable( InReader, Index, InDepth );
    }
    case LUA_TFUNCTION:
    {
        Lumen::TSharedPtr<Lumen::Lua::FLuaCallable> Callable = Lumen::Lua::ReferenceFunction( State, Index );
        if ( not Callable )
        {
            return Unreadable( InReader, Lumen::Script::EScriptErrorCode::BudgetExceeded,
                               "a function could not be kept: out of memory" );
        }
        return Lumen::Script::FValue::MakeOpaque( Lumen::StaticCastSharedPtr<Lumen::Parser::IParserOpaque>( Callable ) );
    }
    case LUA_TUSERDATA:
    {
        if ( void *const Object = Lumen::Lua::FindBox( State, Index, Lumen::Lua::EBoxKind::Object ) )
        {
            return Lumen::Script::FValue::MakeOpaque( Lumen::StaticCastSharedPtr<Lumen::Parser::IParserOpaque>(
                static_cast<Lumen::Lua::FObjectBox *>( Object )->Object ) );
        }
        if ( void *const Callable = Lumen::Lua::FindBox( State, Index, Lumen::Lua::EBoxKind::Callable ) )
        {
            return Lumen::Script::FValue::MakeOpaque( Lumen::StaticCastSharedPtr<Lumen::Parser::IParserOpaque>(
                static_cast<Lumen::Lua::FCallableBox *>( Callable )->Callable ) );
        }
        return Unreadable( InReader, Lumen::Script::EScriptErrorCode::TypeMismatch,
                           "a subscription cannot be passed to the engine" );
    }
    default:
    {
        return Unreadable( InReader, Lumen::Script::EScriptErrorCode::TypeMismatch,
                           Lumen::FString( "a " ) + lua_typename( State, lua_type( State, Index ) ) +
                               " cannot be passed to the engine" );
    }
    }
}

/* */

void PushObjectMetatable ( lua_State *InState, const Lumen::Script::FObjectType &InType ) noexcept;

/** @brief Calls the method of an object: `Object:Method( ... )`. */
Lumen::Script::TScriptResult<Lumen::Script::FValue> ObjectMethod ( lua_State *const InState ) noexcept
{
    const auto *const Method = static_cast<const Lumen::Script::FMethod *>( lua_touserdata( InState, lua_upvalueindex( 1 ) ) );
    auto *const Box = static_cast<Lumen::Lua::FObjectBox *>( Lumen::Lua::FindBox( InState, 1, Lumen::Lua::EBoxKind::Object ) );
    if ( Box == nullptr )
    {
        return Lumen::MakeUnexpected(
            Lumen::Script::FScriptError{ .Code    = Lumen::Script::EScriptErrorCode::TypeMismatch,
                                         .Message = "a method is called on its object: use `object:Method( ... )`." } );
    }

    LUMEN_EXPECT( Arguments, Lumen::Lua::ReadArguments( InState, 2 ) );
    return Method->Invoke( Box->Object->GetInstance(), Arguments );
}

/** @brief Calls a C++ callable held by a script. */
Lumen::Script::TScriptResult<Lumen::Script::FValue> CallableCall ( lua_State *const InState ) noexcept
{
    auto *const Box =
        static_cast<Lumen::Lua::FCallableBox *>( Lumen::Lua::FindBox( InState, 1, Lumen::Lua::EBoxKind::Callable ) );
    if ( Box == nullptr )
    {
        return Lumen::MakeUnexpected( Lumen::Script::FScriptError{ .Code    = Lumen::Script::EScriptErrorCode::TypeMismatch,
                                                                   .Message = "this is not a callable of the engine." } );
    }
    LUMEN_EXPECT( Arguments, Lumen::Lua::ReadArguments( InState, 2 ) );
    return Box->Callable->Call( Arguments );
}

/* */

template <typename TBox, Lumen::Lua::EBoxKind InKind> Lumen::Int32 BoxGc ( lua_State *const InState ) noexcept
{
    if ( auto *const Box = static_cast<TBox *>( Lumen::Lua::FindBox( InState, 1, InKind ) ) )
    {
        std::destroy_at( Box );
    }
    return 0;
}

/* */

Lumen::Int32 SubscriptionUnsubscribe ( lua_State *const InState ) noexcept
{
    if ( auto *const Box = static_cast<Lumen::Lua::FSubscriptionBox *>(
             Lumen::Lua::FindBox( InState, 1, Lumen::Lua::EBoxKind::Subscription ) ) )
    {
        Box->Subscription.Reset();
    }
    return 0;
}

/* */

Lumen::Int32 SubscriptionIsActive ( lua_State *const InState ) noexcept
{
    const auto *const Box =
        static_cast<Lumen::Lua::FSubscriptionBox *>( Lumen::Lua::FindBox( InState, 1, Lumen::Lua::EBoxKind::Subscription ) );
    lua_pushboolean( InState, Box != nullptr and static_cast<Lumen::Bool>( Box->Subscription ) ? 1 : 0 );
    return 1;
}

/* */

/** @brief Leaves the metatable of InType on the stack, creating it with its methods the first time. */
void PushObjectMetatable ( lua_State *const InState, const Lumen::Script::FObjectType &InType ) noexcept
{
    luaL_checkstack( InState, 6, "too many values" );
    lua_getfield( InState, LUA_REGISTRYINDEX, Lumen::Lua::ObjectTypesKey );
    const auto Token = static_cast<lua_Integer>( InType.TypeToken );
    if ( lua_rawgeti( InState, -1, Token ) == LUA_TTABLE )
    {
        lua_remove( InState, -2 );
        return;
    }
    lua_pop( InState, 1 );

    lua_newtable( InState ); /**< meta */
    lua_newtable( InState ); /**< methods */
    for ( const Lumen::Script::FMethod &Method : InType.Methods )
    {
        lua_pushlstring( InState, Method.Name.data(), Method.Name.size() );
        lua_pushlightuserdata( InState, const_cast<Lumen::Script::FMethod *>( &Method ) );
        lua_pushcclosure( InState, Lumen::Lua::ValueThunk<ObjectMethod>, 1 );
        lua_rawset( InState, -3 );
    }
    lua_setfield( InState, -2, "__index" );
    lua_pushcclosure( InState, BoxGc<Lumen::Lua::FObjectBox, Lumen::Lua::EBoxKind::Object>, 0 );
    lua_setfield( InState, -2, "__gc" );
    lua_pushlstring( InState, InType.Name.data(), InType.Name.size() );
    lua_setfield( InState, -2, "__name" );

    lua_pushvalue( InState, -1 );
    lua_rawseti( InState, -3, Token );
    lua_remove( InState, -2 );
}

/* */

void PushObject ( lua_State *const InState, const Lumen::TSharedPtr<Lumen::Script::FScriptObject> &InObject ) noexcept
{
    PushObjectMetatable( InState, InObject->GetType() );
    void *const Memory = lua_newuserdatauv( InState, sizeof( Lumen::Lua::FObjectBox ), 0 );
    new ( Memory ) Lumen::Lua::FObjectBox{ .Header = { Lumen::Lua::EBoxKind::Object }, .Object = InObject };
    lua_insert( InState, -2 );
    lua_setmetatable( InState, -2 );
}

/* */

void PushCallable ( lua_State *const InState, const Lumen::TSharedPtr<Lumen::Script::ICallable> &InCallable ) noexcept
{
    /** A function of this very state goes back as itself. */
    if ( const auto *const Own = dynamic_cast<const Lumen::Lua::FLuaCallable *>( InCallable.Get() );
         Own != nullptr and Own->BelongsTo( Lumen::Lua::ContextOf( InState ) ) )
    {
        lua_rawgeti( InState, LUA_REGISTRYINDEX, Own->GetReference() );
        return;
    }

    luaL_checkstack( InState, 3, "too many values" );
    lua_getfield( InState, LUA_REGISTRYINDEX, Lumen::Lua::CallableMetaKey );
    void *const Memory = lua_newuserdatauv( InState, sizeof( Lumen::Lua::FCallableBox ), 0 );
    new ( Memory ) Lumen::Lua::FCallableBox{ .Header = { Lumen::Lua::EBoxKind::Callable }, .Callable = InCallable };
    lua_insert( InState, -2 );
    lua_setmetatable( InState, -2 );
}

/* */

void PushAt ( lua_State *const InState, const Lumen::Script::FValue &InValue, const Lumen::Int32 InDepth ) noexcept
{
    luaL_checkstack( InState, 4, "too many values" );
    switch ( InValue.Kind )
    {
    case Lumen::Parser::EValueKind::Null:
    {
        lua_pushnil( InState );
        return;
    }
    case Lumen::Parser::EValueKind::Bool:
    {
        lua_pushboolean( InState, InValue.bBoolean ? 1 : 0 );
        return;
    }
    case Lumen::Parser::EValueKind::Integer:
    {
        constexpr auto Largest = static_cast<Lumen::UInt64>( std::numeric_limits<lua_Integer>::max() );
        if ( not InValue.bNegative and InValue.Magnitude <= Largest )
        {
            lua_pushinteger( InState, static_cast<lua_Integer>( InValue.Magnitude ) );
        }
        else if ( InValue.bNegative and InValue.Magnitude <= Largest )
        {
            lua_pushinteger( InState, -static_cast<lua_Integer>( InValue.Magnitude ) );
        }
        else
        {
            const auto Real = static_cast<lua_Number>( InValue.Magnitude );
            lua_pushnumber( InState, InValue.bNegative ? -Real : Real );
        }
        return;
    }
    case Lumen::Parser::EValueKind::Float:
    {
        lua_pushnumber( InState, InValue.Real );
        return;
    }
    case Lumen::Parser::EValueKind::String:
    case Lumen::Parser::EValueKind::Text:
    {
        lua_pushlstring( InState, InValue.Text.data(), InValue.Text.size() );
        return;
    }
    case Lumen::Parser::EValueKind::Array:
    {
        lua_createtable( InState, static_cast<Lumen::Int32>( InValue.Items.size() ), 0 );
        lua_Integer Position = 1;
        for ( const Lumen::Script::FValue &Item : InValue.Items )
        {
            PushAt( InState, Item, InDepth + 1 );
            lua_rawseti( InState, -2, Position++ );
        }
        return;
    }
    case Lumen::Parser::EValueKind::Object:
    {
        lua_createtable( InState, 0, static_cast<Lumen::Int32>( InValue.Items.size() ) );
        for ( Lumen::USize Member = 0ULL; Member < InValue.Items.size(); ++Member )
        {
            PushAt( InState, InValue.Items[Member], InDepth + 1 );
            lua_setfield( InState, -2, InValue.Keys[Member].c_str() );
        }
        return;
    }
    case Lumen::Parser::EValueKind::Opaque:
    {
        if ( const auto Object = Lumen::Script::FindObject( InValue ) )
        {
            PushObject( InState, Object );
        }
        else if ( const auto Callable = Lumen::Script::FindCallable( InValue ) )
        {
            PushCallable( InState, Callable );
        }
        else
        {
            const Lumen::FStringView Name = InValue.Opaque ? InValue.Opaque->GetTypeName() : Lumen::FStringView( "opaque" );
            lua_pushlstring( InState, Name.data(), Name.size() );
        }
        return;
    }
    }
    lua_pushnil( InState );
}

/* */

Lumen::Int32 PushValueThunk ( lua_State *const InState ) noexcept
{
    Lumen::Lua::PushValue( InState, *static_cast<const Lumen::Script::FValue *>( lua_touserdata( InState, 1 ) ) );
    return 1;
}

/* */

Lumen::Int32 PushSubscriptionThunk ( lua_State *const InState ) noexcept
{
    auto &Subscription = *static_cast<Lumen::TUniquePtr<Lumen::Runtime::FScriptSubscription> *>( lua_touserdata( InState, 1 ) );
    luaL_checkstack( InState, 3, "too many values" );
    lua_getfield( InState, LUA_REGISTRYINDEX, Lumen::Lua::SubscriptionMetaKey );
    void *const Memory = lua_newuserdatauv( InState, sizeof( Lumen::Lua::FSubscriptionBox ), 0 );
    new ( Memory ) Lumen::Lua::FSubscriptionBox{ .Header       = { Lumen::Lua::EBoxKind::Subscription },
                                                 .Subscription = std::move( Subscription ) };
    lua_insert( InState, -2 );
    lua_setmetatable( InState, -2 );
    return 1;
}

/* */

/** @brief Pcall of a one-argument C function that leaves one value; the failure goes into OutError. */
Lumen::Bool
CallProtected ( lua_State *const InState, lua_CFunction InFunction, void *const InPayload, Lumen::Lua::FRaise &OutError ) noexcept
{
    if ( lua_checkstack( InState, 4 ) == 0 )
    {
        OutError.Set( Lumen::Script::EScriptErrorCode::Unavailable, "the Lua stack is full." );
        return false;
    }
    lua_pushcfunction( InState, InFunction );
    lua_pushlightuserdata( InState, InPayload );
    const Lumen::Int32 Status = lua_pcall( InState, 1, 1, 0 );
    if ( Status == LUA_OK )
    {
        return true;
    }
    if ( Status == LUA_ERRMEM )
    {
        OutError.Set( Lumen::Script::EScriptErrorCode::BudgetExceeded, "out of memory while handing a value to the script." );
    }
    else
    {
        OutError.Set( Lumen::Lua::ReadError( InState, -1 ) );
    }
    lua_pop( InState, 1 );
    return false;
}

} // namespace

/**
 * Public
 */

void *Lumen::Lua::FindBox ( lua_State *const InState, const Int32 InIndex, const EBoxKind InKind ) noexcept
{
    if ( lua_type( InState, InIndex ) != LUA_TUSERDATA )
    {
        return nullptr;
    }
    void *const Box = lua_touserdata( InState, InIndex );
    return static_cast<const FBoxHeader *>( Box )->Kind == InKind ? Box : nullptr;
}

/* */

Lumen::Script::TScriptResult<Lumen::Script::FValue>
Lumen::Lua::ReadValue ( lua_State *const InState, const Int32 InIndex, const EReadMode InMode ) noexcept
{
    FLuaReader Reader;
    Reader.State = InState;
    Reader.Mode  = InMode;
    return ReadAt( Reader, InIndex, 0 );
}

/* */

Lumen::Script::TScriptResult<Lumen::TVector<Lumen::Script::FValue>> Lumen::Lua::ReadArguments ( lua_State *const InState,
                                                                                                const Int32 InFirst ) noexcept
{
    TVector<Script::FValue> Arguments;
    const Int32 Top = lua_gettop( InState );
    for ( Int32 Index = InFirst; Index <= Top; ++Index )
    {
        auto Argument = ReadValue( InState, Index, EReadMode::Strict );
        if ( not Argument )
        {
            Argument.Error().Message = std::format( "argument {}: {}", Index - InFirst + 1, Argument.Error().Message );
            return MakeUnexpected( std::move( Argument.Error() ) );
        }
        Arguments.push_back( std::move( *Argument ) );
    }
    return Arguments;
}

/* */

void Lumen::Lua::PushValue ( lua_State *const InState, const Script::FValue &InValue ) noexcept
{
    PushAt( InState, InValue, 0 );
}

/* */

Lumen::Bool Lumen::Lua::PushProtected ( lua_State *const InState, const Script::FValue &InValue, FRaise &OutError ) noexcept
{
    return CallProtected( InState, PushValueThunk, const_cast<Script::FValue *>( &InValue ), OutError );
}

/* */

Lumen::Bool Lumen::Lua::PushSubscriptionProtected ( lua_State *const InState,
                                                    TUniquePtr<Runtime::FScriptSubscription> &InOutSubscription,
                                                    FRaise &OutError ) noexcept
{
    return CallProtected( InState, PushSubscriptionThunk, &InOutSubscription, OutError );
}

/* */

void Lumen::Lua::CreateBoxMetatables ( lua_State *const InState ) noexcept
{
    luaL_newmetatable( InState, CallableMetaKey );
    lua_pushcfunction( InState, ValueThunk<CallableCall> );
    lua_setfield( InState, -2, "__call" );
    lua_pushcclosure( InState, BoxGc<Lumen::Lua::FCallableBox, Lumen::Lua::EBoxKind::Callable>, 0 );
    lua_setfield( InState, -2, "__gc" );
    lua_pushstring( InState, "Callable" );
    lua_setfield( InState, -2, "__name" );
    lua_pop( InState, 1 );

    luaL_newmetatable( InState, SubscriptionMetaKey );
    lua_newtable( InState );
    lua_pushcfunction( InState, SubscriptionUnsubscribe );
    lua_setfield( InState, -2, "Unsubscribe" );
    lua_pushcfunction( InState, SubscriptionIsActive );
    lua_setfield( InState, -2, "IsActive" );
    lua_setfield( InState, -2, "__index" );
    lua_pushcclosure( InState, BoxGc<Lumen::Lua::FSubscriptionBox, Lumen::Lua::EBoxKind::Subscription>, 0 );
    lua_setfield( InState, -2, "__gc" );
    lua_pushstring( InState, "Subscription" );
    lua_setfield( InState, -2, "__name" );
    lua_pop( InState, 1 );
}
