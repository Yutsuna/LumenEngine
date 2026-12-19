/**
 * @file ScriptMarshal.inl
 * @brief Marshaling inline implementation.
 */

#pragma once

#include <Script/ScriptMarshal.hpp>

#include <Algo/ForEach.hpp>

#include <Concepts/IsVoid.hpp>
#include <Concepts/SameAs.hpp>

#include <format>
#include <tuple>
#include <utility>

/**
 * Private
 */

namespace Lumen
{

namespace Script
{

    namespace Internal
    {

        template <typename TMethod> struct TMethodTraits;

        template <typename TReturn, typename TClass, typename... TArguments>
        struct TMethodTraits<TReturn ( TClass::* )( TArguments... ) noexcept>
        {
            using FArguments = std::tuple<std::remove_cvref_t<TArguments>...>;
        };

        template <typename TReturn, typename TClass, typename... TArguments>
        struct TMethodTraits<TReturn ( TClass::* )( TArguments... ) const noexcept>
        {
            using FArguments = std::tuple<std::remove_cvref_t<TArguments>...>;
        };

        /* */

        /** @brief void, TExpected or a plain value, as a script result. */
        template <typename TCall> TScriptResult<FValue> MarshalResult ( TCall &&InCall ) noexcept
        {
            using FResult = decltype( InCall() );

            if constexpr ( Concepts::CIsVoid<FResult> )
            {
                InCall();
                return FValue::MakeNull();
            }
            else
            {
                decltype( auto ) Result = InCall();
                if constexpr ( requires { Result.Error(); } )
                {
                    using Lumen::ConvertError;
                    if ( not Result )
                    {
                        return MakeUnexpected( ConvertError( Lumen::Internal::TErrorTag<FScriptError>{}, Result.Error() ) );
                    }
                    if constexpr ( Concepts::CIsVoid<decltype( *Result )> )
                    {
                        return FValue::MakeNull();
                    }
                    else
                    {
                        return ToValue( *Result );
                    }
                }
                else
                {
                    return ToValue( Result );
                }
            }
        }

        /* */

        /** @brief How many arguments a call must give: all of them but the trailing free-form values. */
        template <typename TArguments, USize... Indices>
        consteval USize CountRequiredArguments ( LUMEN_UNUSED const std::index_sequence<Indices...> InSequence ) noexcept
        {
            USize Required = 0ULL;
            ( ( Required = Concepts::CSameAs<std::tuple_element_t<Indices, TArguments>, FValue> ? Required : Indices + 1ULL ),
              ... );
            return Required;
        }

        /* */

        template <typename TObject, auto InMethod> struct TMethodThunk
        {
            using FArguments = TMethodTraits<decltype( InMethod )>::FArguments;

            static TScriptResult<FValue> Invoke ( void *InInstance, TSpan<const FValue> InArguments ) noexcept
            {
                constexpr USize Arity    = std::tuple_size_v<FArguments>;
                constexpr USize Required = CountRequiredArguments<FArguments>( std::make_index_sequence<Arity>{} );
                if ( InArguments.size() < Required or InArguments.size() > Arity )
                {
                    const FString Expected =
                        Required == Arity ? std::format( "{}", Arity ) : std::format( "{} to {}", Required, Arity );
                    return MakeScriptFailure( EScriptErrorCode::InvalidArguments,
                                              std::format( "expected {} argument(s), got {}", Expected, InArguments.size() ) );
                }
                return Apply( *static_cast<TObject *>( InInstance ), InArguments, std::make_index_sequence<Arity>{} );
            }

            template <USize... Indices>
            static TScriptResult<FValue> Apply ( TObject &InObject,
                                                 LUMEN_UNUSED TSpan<const FValue> InArguments,
                                                 std::index_sequence<Indices...> /** InSequence */ ) noexcept
            {
                FCallArena Arena;
                FArguments Arguments{};
                TScriptResult<void> Status{};

                LUMEN_UNUSED const auto Bind = [&] ( const FValue &InValue, auto &OutArgument,
                                                     const USize InPosition ) noexcept -> Bool
                {
                    auto Converted = FromValue<std::remove_cvref_t<decltype( OutArgument )>>(
                        InValue, Arena, std::format( "argument {}", InPosition ) );
                    if ( not Converted )
                    {
                        Status = MakeUnexpected( Converted.Error() );
                        return false;
                    }
                    OutArgument = std::move( *Converted );
                    return true;
                };

                if ( not( ( Indices >= InArguments.size() or
                            Bind( InArguments[Indices], std::get<Indices>( Arguments ), Indices + 1U ) ) and
                          ... ) )
                {
                    return MakeUnexpected( Status.Error() );
                }
                return MarshalResult( [&] () noexcept -> decltype( auto )
                {
                    return ( InObject.*InMethod )( std::get<Indices>( Arguments )... );
                } );
            }
        };

    } // namespace Internal

} // namespace Script

} // namespace Lumen

/**
 * Public
 */

template <Lumen::Script::CMarshalable TValue> Lumen::Script::FValue Lumen::Script::ToValue ( const TValue &InValue ) noexcept
{
    return Parser::Serialize( InValue );
}

/* */

template <Lumen::Script::CMarshalable TValue>
    requires( not std::is_reference_v<TValue> )
Lumen::Script::FValue Lumen::Script::TakeValue ( TValue &&InValue ) noexcept
{
    if constexpr ( requires { Parser::TParserBinding<TValue>::Take( std::move( InValue ) ); } )
    {
        return Parser::TParserBinding<TValue>::Take( std::move( InValue ) );
    }
    else
    {
        return ToValue( InValue );
    }
}

/* */

template <Lumen::Script::CMarshalable TValue>
Lumen::Script::TScriptResult<TValue>
Lumen::Script::FromValue ( const FValue &InValue, FCallArena &InArena, const FStringView InPath ) noexcept
{
    const Parser::FDeserializeOptions Options{ .bCoerceStrings = true, .Arena = &InArena };
    TValue Result{};
    if ( const Parser::TParseResult<void> Bound = Parser::Internal::DeserializeValue( InValue, Result, InPath, Options );
         not Bound )
    {
        return MakeUnexpected( ConvertError( Lumen::Internal::TErrorTag<FScriptError>{}, Bound.Error() ) );
    }
    return Result;
}

/* */

template <typename TObject, auto InMethod>
consteval Lumen::Script::FMethod Lumen::Script::MakeMethod ( const FStringView InName ) noexcept
{
    return FMethod{ .Name = InName, .Invoke = &Internal::TMethodThunk<TObject, InMethod>::Invoke };
}

/* */

inline Lumen::Parser::FParserValue Lumen::Parser::TParserBinding<Lumen::FStringView>::Serialize ( const FStringView &InValue )
{
    return FParserValue::MakeString( FString( InValue ) );
}

/* */

inline Lumen::Parser::TParseResult<void> Lumen::Parser::TParserBinding<Lumen::FStringView>::Deserialize (
    const FParserValue &InNode, FStringView &OutValue, const FStringView InPath, const FDeserializeOptions &InOptions )
{
    if ( InOptions.Arena == nullptr )
    {
        return MakeTypeMismatchFailure( "a string view needs an arena", InNode.Location, FString( InPath ) );
    }
    FString &Storage = InOptions.Arena->Emplace<FString>();
    LUMEN_TRY( Internal::DeserializeValue( InNode, Storage, InPath, InOptions ) );
    OutValue = Storage;
    return {};
}

/* */

template <typename TElement>
Lumen::Parser::FParserValue
Lumen::Parser::TParserBinding<Lumen::TSpan<const TElement>>::Serialize ( const TSpan<const TElement> &InValue )
{
    FParserValue Node = FParserValue::MakeArray();
    Algo::ForEach( InValue, [&Node] ( const TElement &InElement )
    {
        Node.Items.push_back( Lumen::Parser::Serialize( InElement ) );
    } );
    return Node;
}

/* */

template <typename TElement>
Lumen::Parser::TParseResult<void> Lumen::Parser::TParserBinding<Lumen::TSpan<const TElement>>::Deserialize (
    const FParserValue &InNode, TSpan<const TElement> &OutValue, const FStringView InPath, const FDeserializeOptions &InOptions )
{
    if ( InOptions.Arena == nullptr )
    {
        return MakeTypeMismatchFailure( "a span needs an arena", InNode.Location, FString( InPath ) );
    }
    TVector<TElement> &Storage = InOptions.Arena->Emplace<TVector<TElement>>();
    LUMEN_TRY( Internal::DeserializeValue( InNode, Storage, InPath, InOptions ) );
    OutValue = Storage;
    return {};
}

/* */

template <typename TObject>
Lumen::Parser::FParserValue
Lumen::Parser::TParserBinding<Lumen::TSharedPtr<TObject>>::Serialize ( const TSharedPtr<TObject> & /** InValue */ )
{
    return FParserValue::MakeNull();
}

/* */

template <typename TObject>
Lumen::Parser::TParseResult<void>
Lumen::Parser::TParserBinding<Lumen::TSharedPtr<TObject>>::Deserialize ( const FParserValue &InNode,
                                                                         TSharedPtr<TObject> &OutValue,
                                                                         const FStringView InPath,
                                                                         const FDeserializeOptions & /** InOptions */ )
{
    if ( InNode.Kind != EValueKind::Null )
    {
        return MakeTypeMismatchFailure( "this field is native-only and cannot be set from a script", InNode.Location,
                                        FString( InPath ) );
    }
    OutValue.Reset();
    return {};
}

/* */

inline Lumen::Parser::FParserValue Lumen::Parser::TParserBinding<Lumen::TSharedPtr<Lumen::Script::ICallable>>::Serialize (
    const TSharedPtr<Script::ICallable> &InValue )
{
    return FParserValue::MakeOpaque( StaticCastSharedPtr<IParserOpaque>( InValue ) );
}

/* */

inline Lumen::Parser::TParseResult<void> Lumen::Parser::TParserBinding<Lumen::TSharedPtr<Lumen::Script::ICallable>>::Deserialize (
    const FParserValue &InNode,
    TSharedPtr<Script::ICallable> &OutValue,
    const FStringView InPath,
    const FDeserializeOptions & /** InOptions */ )
{
    TSharedPtr<Script::ICallable> Callable = Script::FindCallable( InNode );
    if ( not Callable and InNode.Kind != EValueKind::Null )
    {
        return MakeTypeMismatchFailure( "expected a function", InNode.Location, FString( InPath ) );
    }
    OutValue = std::move( Callable );
    return {};
}
