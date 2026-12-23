/**
 * @file NativeBind.inl
 * @brief Implementation of the generic C++ function binder.
 */

#pragma once

#include <Lua/Api/NativeBind.hpp>

#include <Lua/Marshal/LuaValueFunction.hpp>
#include <Lua/Marshal/LuaValueReader.hpp>

#include <Concepts/IsVoid.hpp>

#include <Script/ScriptMarshal.hpp>

#include <Templates/Invoke.hpp>

#include <format>
#include <tuple>
#include <type_traits>
#include <utility>

/* */

template <typename TReturn, typename... TArguments>
struct Lumen::Lua::TNativeFunctionTraits<TReturn ( * )( TArguments... ) noexcept>
{
    using FResult    = TReturn;
    using FArguments = std::tuple<std::remove_cvref_t<TArguments>...>;
};

/* */

template <typename TReturn, typename... TArguments> struct Lumen::Lua::TNativeFunctionTraits<TReturn ( * )( TArguments... )>
{
    using FResult    = TReturn;
    using FArguments = std::tuple<std::remove_cvref_t<TArguments>...>;
};

/* */

template <typename TObject, typename TReturn, typename... TArguments>
struct Lumen::Lua::TNativeFunctionTraits<TReturn ( TObject::* )( TArguments... ) const noexcept>
{
    using FResult    = TReturn;
    using FArguments = std::tuple<TObject, std::remove_cvref_t<TArguments>...>;
};

/* */

template <typename TObject, typename TReturn, typename... TArguments>
struct Lumen::Lua::TNativeFunctionTraits<TReturn ( TObject::* )( TArguments... ) noexcept>
{
    using FResult    = TReturn;
    using FArguments = std::tuple<TObject, std::remove_cvref_t<TArguments>...>;
};

/* */

template <auto InFunction>
Lumen::Script::TScriptResult<Lumen::Script::FValue>
Lumen::Lua::TNativeFunction<InFunction>::CallBody ( lua_State *const InState ) noexcept
{
    using FArguments =  TNativeFunctionTraits<decltype( InFunction )>::FArguments;
    using FResult    =  TNativeFunctionTraits<decltype( InFunction )>::FResult;

    constexpr USize Arity = std::tuple_size_v<FArguments>;
    const Int32 Count     = lua_gettop( InState );
    if ( std::cmp_not_equal(Count , Arity) )
    {
        return Script::MakeScriptFailure( Script::EScriptErrorCode::InvalidArguments,
                                          std::format( "expected {} argument(s), got {}", Arity, Count ) );
    }

    Script::FCallArena Arena;
    FArguments Arguments{};
    Script::TScriptResult<void> Status{};

    const Bool bBound = [&]<USize... Indices>( std::index_sequence<Indices...> ) -> Bool
    {
        return ( [&] () -> Bool
        {
            auto Value = ReadValue( InState, static_cast<Int32>( Indices ) + 1, EReadMode::Strict );
            if ( not Value )
            {
                Status = MakeUnexpected( std::move( Value.Error() ) );
                return false;
            }
            auto Converted = Script::FromValue<std::tuple_element_t<Indices, FArguments>>(
                *Value, Arena, std::format( "argument {}", Indices + 1U ) );
            if ( not Converted )
            {
                Status = MakeUnexpected( std::move( Converted.Error() ) );
                return false;
            }
            std::get<Indices>( Arguments ) = std::move( *Converted );
            return true;
        }() and ... );
    }( std::make_index_sequence<Arity>{} );

    if ( not bBound )
    {
        return MakeUnexpected( std::move( Status.Error() ) );
    }

    return std::apply( [&] ( auto &...InArguments ) -> Script::TScriptResult<Script::FValue>
    {
        if constexpr ( Concepts::CIsVoid<FResult> )
        {
            Lumen::Invoke( InFunction, InArguments... );
            return Script::FValue::MakeNull();
        }
        else
        {
            return Script::ToValue( Lumen::Invoke( InFunction, InArguments... ) );
        }
    }, Arguments );
}

/* */

template <auto InFunction> consteval Lumen::Lua::FLuaNativeBinding Lumen::Lua::Bind ( const FStringView InName ) noexcept
{
    return FLuaNativeBinding{ .Name = InName, .Call = &ValueFunction<&TNativeFunction<InFunction>::CallBody> };
}
