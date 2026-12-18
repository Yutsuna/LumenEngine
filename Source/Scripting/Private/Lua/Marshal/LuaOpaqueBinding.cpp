/**
 * @file LuaOpaqueBinding.cpp
 * @brief The metatables of engine objects and callables.
 */

#include <Lua/Marshal/LuaOpaqueBinding.hpp>

#include <Lua/Marshal/LuaBox.hpp>
#include <Lua/Marshal/LuaFunction.hpp>
#include <Lua/Marshal/LuaValueFunction.hpp>
#include <Lua/Marshal/LuaValueReader.hpp>
#include <Lua/State/LuaState.hpp>

#include <Script/ScriptValue.hpp>

#include <format>

/**
 * Private
 */

namespace
{

constexpr const Lumen::AnsiChar *CallableMetaKey = "Lumen.Callable";
constexpr const Lumen::AnsiChar *ObjectTypesKey  = "Lumen.ObjectTypes";

/** @brief Room for what building a metatable stacks. */
constexpr Lumen::Int32 BuildRoom = 6;

/* */

/** @brief The object or callable held by the box at InIndex, as a document node (empty when it is no box). */
Lumen::Script::FValue HeldValue ( lua_State *const InState, const Lumen::Int32 InIndex ) noexcept
{
    const Lumen::Lua::FOpaqueBox *const Box = Lumen::Lua::FindBox( InState, InIndex );
    return Box != nullptr ? Lumen::Script::FValue::MakeOpaque( Box->Opaque ) : Lumen::Script::FValue::MakeNull();
}

/* */

/** @brief `object:Method( ... )`: upvalue 1 is the method, upvalue 2 the type it belongs to. */
Lumen::Script::TScriptResult<Lumen::Script::FValue> CallMethod ( lua_State *const InState ) noexcept
{
    const auto *const Method = static_cast<const Lumen::Script::FMethod *>( lua_touserdata( InState, lua_upvalueindex( 1 ) ) );
    const auto *const Type = static_cast<const Lumen::Script::FObjectType *>( lua_touserdata( InState, lua_upvalueindex( 2 ) ) );

    const Lumen::TSharedPtr<Lumen::Script::FScriptObject> Object = Lumen::Script::FindObject( HeldValue( InState, 1 ) );
    if ( not Object or Object->GetType().TypeToken != Type->TypeToken )
    {
        return Lumen::Script::MakeScriptFailure(
            Lumen::Script::EScriptErrorCode::TypeMismatch,
            std::format( "`{}` is a method of {}: call it on its object, `object:{}( ... )`.", Method->Name, Type->Name,
                         Method->Name ) );
    }

    LUMEN_EXPECT( Arguments, Lumen::Lua::ReadArguments( InState, 2 ) );
    return Method->Invoke( Object->GetInstance(), Arguments );
}

/* */

/** @brief `callable( ... )`: calls the C++ function the userdata holds. */
Lumen::Script::TScriptResult<Lumen::Script::FValue> CallCallable ( lua_State *const InState ) noexcept
{
    const Lumen::TSharedPtr<Lumen::Script::ICallable> Callable = Lumen::Script::FindCallable( HeldValue( InState, 1 ) );
    if ( not Callable )
    {
        return Lumen::Script::MakeScriptFailure( Lumen::Script::EScriptErrorCode::TypeMismatch,
                                                 "this is not a callable of the engine." );
    }

    LUMEN_EXPECT( Arguments, Lumen::Lua::ReadArguments( InState, 2 ) );
    return Callable->Call( Arguments );
}

/* */

/** @brief Gives the metatable on top of the stack its name and its collector. */
void Describe ( lua_State *const InState, const Lumen::FStringView InName ) noexcept
{
    lua_pushcfunction( InState, Lumen::Lua::CollectBox );
    lua_setfield( InState, -2, "__gc" );
    lua_pushlstring( InState, InName.data(), InName.size() );
    lua_setfield( InState, -2, "__name" );
}

/* */

/** @brief Builds the metatable of InType: `__index` holds one closure per method. */
void BuildObjectMetatable ( lua_State *const InState, const Lumen::Script::FObjectType &InType ) noexcept
{
    lua_newtable( InState );
    Describe( InState, InType.Name );

    lua_newtable( InState );
    for ( const Lumen::Script::FMethod &Method : InType.Methods )
    {
        lua_pushlstring( InState, Method.Name.data(), Method.Name.size() );
        lua_pushlightuserdata( InState, const_cast<Lumen::Script::FMethod *>( &Method ) );
        lua_pushlightuserdata( InState, const_cast<Lumen::Script::FObjectType *>( &InType ) );
        lua_pushcclosure( InState, Lumen::Lua::ValueFunction<CallMethod>, 2 );
        lua_rawset( InState, -3 );
    }
    lua_setfield( InState, -2, "__index" );
}

/* */

/** @brief Leaves the metatable of InType on the stack; it is built the first time and kept for the state. */
void PushObjectMetatable ( lua_State *const InState, const Lumen::Script::FObjectType &InType ) noexcept
{
    luaL_checkstack( InState, BuildRoom, "too many values" );
    lua_getfield( InState, LUA_REGISTRYINDEX, ObjectTypesKey );

    const auto Token = static_cast<lua_Integer>( InType.TypeToken );
    if ( lua_rawgeti( InState, -1, Token ) != LUA_TTABLE )
    {
        lua_pop( InState, 1 );
        BuildObjectMetatable( InState, InType );
        lua_pushvalue( InState, -1 );
        lua_rawseti( InState, -3, Token );
    }
    lua_remove( InState, -2 );
}

/* */

void PushCallable ( lua_State *const InState,
                    const Lumen::TSharedPtr<Lumen::Script::ICallable> &InCallable,
                    const Lumen::TSharedPtr<Lumen::Parser::IParserOpaque> &InOpaque ) noexcept
{
    const auto *const Function = dynamic_cast<const Lumen::Lua::FLuaFunction *>( InCallable.Get() );
    if ( Function != nullptr and Function->BelongsTo( Lumen::Lua::FLuaState::Of( InState ) ) )
    {
        lua_rawgeti( InState, LUA_REGISTRYINDEX, Function->GetReference() );
        return;
    }

    luaL_checkstack( InState, BuildRoom, "too many values" );
    luaL_getmetatable( InState, CallableMetaKey );
    Lumen::Lua::PushBox( InState, InOpaque );
}

} // namespace

/**
 * Public
 */

void Lumen::Lua::CreateOpaqueMetatables ( lua_State *const InState ) noexcept
{
    luaL_newmetatable( InState, CallableMetaKey );
    lua_pushcfunction( InState, ValueFunction<CallCallable> );
    lua_setfield( InState, -2, "__call" );
    Describe( InState, "Callable" );
    lua_pop( InState, 1 );

    lua_newtable( InState );
    lua_setfield( InState, LUA_REGISTRYINDEX, ObjectTypesKey );
}

/* */

void Lumen::Lua::PushOpaque ( lua_State *const InState, const TSharedPtr<Parser::IParserOpaque> &InOpaque ) noexcept
{
    const Script::FValue Held = Script::FValue::MakeOpaque( InOpaque );
    if ( const TSharedPtr<Script::FScriptObject> Object = Script::FindObject( Held ) )
    {
        PushObjectMetatable( InState, Object->GetType() );
        PushBox( InState, InOpaque );
        return;
    }
    if ( const TSharedPtr<Script::ICallable> Callable = Script::FindCallable( Held ) )
    {
        PushCallable( InState, Callable, InOpaque );
        return;
    }
    lua_pushnil( InState );
}
