/**
 * @file BusScriptCodec.inl
 * @brief Typed entry points behind FBusScriptCodec.
 */

#pragma once

#include <Engine/BusScriptCodec.hpp>

#include <Concepts/ConstructibleFrom.hpp>
#include <Concepts/IsVoid.hpp>

#include <Meta/Reflection.hpp>

#include <format>

/**
 * Private
 */

namespace
{

/** @brief What a script can hand to C++: default constructed, then filled. */
template <typename TValue>
concept CScriptPayload = Lumen::Script::CMarshalable<TValue> and Lumen::Concepts::CConstructibleFrom<TValue>;

/** @brief A reply carrying its own failure, TExpected-like. */
template <typename TReply>
concept CExpectedReply = requires( TReply &InReply ) {
    InReply.Error();
    static_cast<Lumen::Bool>( InReply );
};

/** @brief Whether a reply reaches scripts: nothing, a marshalable value, or a TExpected of either. */
template <typename TReply> consteval Lumen::Bool IsScriptReply () noexcept
{
    if constexpr ( Lumen::Concepts::CIsVoid<TReply> )
    {
        return true;
    }
    else if constexpr ( CExpectedReply<TReply> )
    {
        return IsScriptReply<std::remove_cvref_t<decltype( *std::declval<TReply &>() )>>();
    }
    else
    {
        return Lumen::Script::CMarshalable<TReply>;
    }
}

/* */

/** @brief The type a script receives: the payload of a TExpected, whose error reaches it as a script error. */
template <typename TReply> [[nodiscard]] consteval Lumen::FStringView ReplyTypeName () noexcept
{
    if constexpr ( CExpectedReply<TReply> )
    {
        return Lumen::Meta::TypeName<std::remove_cvref_t<decltype( *std::declval<TReply &>() )>>();
    }
    else
    {
        return Lumen::Meta::TypeName<TReply>();
    }
}

/* */

/** @brief Engine errors reach scripts directly or through FRuntimeError. */
template <typename TError> Lumen::Script::FScriptError ToScriptError ( TError &&InError ) noexcept
{
    using FBare = std::remove_cvref_t<TError>;
    const Lumen::Internal::TErrorTag<Lumen::Script::FScriptError> ScriptTag{};

    if constexpr ( Lumen::Concepts::CSameAs<FBare, Lumen::Script::FScriptError> )
    {
        return std::forward<TError>( InError );
    }
    else if constexpr ( Lumen::Concepts::CSameAs<FBare, Lumen::Runtime::FRuntimeError> )
    {
        return Lumen::Runtime::ConvertError( ScriptTag, std::forward<TError>( InError ) );
    }
    else
    {
        return Lumen::Runtime::ConvertError(
            ScriptTag, Lumen::Runtime::ConvertError( Lumen::Internal::TErrorTag<Lumen::Runtime::FRuntimeError>{},
                                                     std::forward<TError>( InError ) ) );
    }
}

/* */

template <typename TReply> Lumen::Script::TScriptResult<Lumen::Script::FValue> MarshalReply ( TReply &&InReply ) noexcept
{
    using FBare = std::remove_cvref_t<TReply>;

    if constexpr ( CExpectedReply<FBare> )
    {
        if ( not InReply )
        {
            return Lumen::MakeUnexpected( ToScriptError( std::move( InReply.Error() ) ) );
        }
        if constexpr ( Lumen::Concepts::CIsVoid<std::remove_cvref_t<decltype( *InReply )>> )
        {
            return Lumen::Script::FValue::MakeNull();
        }
        else
        {
            return Lumen::Script::TakeValue( std::move( *InReply ) );
        }
    }
    else
    {
        return Lumen::Script::TakeValue( std::move( InReply ) );
    }
}

/* */

/** @brief A null payload means "all defaults", so a topic can be called without "{}". */
template <CScriptPayload TPayload>
Lumen::Script::TScriptResult<TPayload> ReadPayload ( const Lumen::Script::FValue &InPayload,
                                                     Lumen::Script::FCallArena &InArena ) noexcept
{
    if ( InPayload.Kind == Lumen::Parser::EValueKind::Null )
    {
        return TPayload{};
    }
    return Lumen::Script::FromValue<TPayload>( InPayload, InArena );
}

/* */

inline Lumen::Script::FScriptError MakeUnavailableTopic ( const Lumen::FStringView InTopic,
                                                          const Lumen::FStringView InReason ) noexcept
{
    return Lumen::Script::FScriptError{ .Code    = Lumen::Script::EScriptErrorCode::Unavailable,
                                        .Message = std::format( "{}: {}", InTopic, InReason ) };
}

/* */

template <typename TRequest, typename TReply, typename TBus> struct TRequestScriptCodec
{
    static Lumen::Script::TScriptResult<Lumen::Script::FValue> Request ( TBus &InBus,
                                                                         const Lumen::FStringView InTopic,
                                                                         const Lumen::Runtime::FBusRequestContext &InContext,
                                                                         const Lumen::Script::FValue &InPayload,
                                                                         Lumen::Script::FCallArena &InArena ) noexcept
    {
        LUMEN_EXPECT( Payload, ReadPayload<TRequest>( InPayload, InArena ) );
        auto Reply = InBus.Request( Lumen::Runtime::TBusRequestTopic<TRequest, TReply>{ .Name = InTopic }, Payload, InContext );
        if ( not Reply ) [[unlikely]]
        {
            Lumen::Script::FScriptError Error = ToScriptError( std::move( Reply.Error() ) );
            Error.Message                     = std::format( "{}: {}", InTopic, Error.Message );
            return Lumen::MakeUnexpected( std::move( Error ) );
        }
        if constexpr ( Lumen::Concepts::CIsVoid<TReply> )
        {
            return Lumen::Script::FValue::MakeNull();
        }
        else
        {
            return MarshalReply( std::move( *Reply ) );
        }
    }

    /* */

    static Lumen::Script::FValue Schema () noexcept
    {
        return Lumen::Script::DescribeType<TRequest>();
    }

    static constexpr Lumen::Runtime::FBusScriptCodec Value{
        .Contract    = Lumen::Runtime::EBusContract::Request,
        .PayloadType = Lumen::Meta::TypeName<TRequest>(),
        .ReplyType   = ReplyTypeName<TReply>(),
        .Request     = &TRequestScriptCodec::Request,
        .Schema      = &TRequestScriptCodec::Schema,
    };
};

/* */

template <typename TPayload, typename TBus> struct TCommandScriptCodec
{
    static Lumen::Script::TScriptResult<void> Send ( TBus &InBus,
                                                     const Lumen::FStringView InTopic,
                                                     const Lumen::Script::FValue &InPayload,
                                                     Lumen::Script::FCallArena &InArena ) noexcept
    {
        LUMEN_EXPECT( Payload, ReadPayload<TPayload>( InPayload, InArena ) );
        if ( not InBus.Send( Lumen::Runtime::TBusCommandTopic<TPayload>{ .Name = InTopic }, Payload ) ) [[unlikely]]
        {
            return Lumen::MakeUnexpected( MakeUnavailableTopic( InTopic, "no subscriber, command dropped" ) );
        }
        return {};
    }

    /* */

    static Lumen::Script::FValue Schema () noexcept
    {
        return Lumen::Script::DescribeType<TPayload>();
    }

    static constexpr Lumen::Runtime::FBusScriptCodec Value{
        .Contract    = Lumen::Runtime::EBusContract::Command,
        .PayloadType = Lumen::Meta::TypeName<TPayload>(),
        .Send        = &TCommandScriptCodec::Send,
        .Schema      = &TCommandScriptCodec::Schema,
    };
};

/* */

template <typename TPayload, typename TBus> struct TEventScriptCodec
{
    static void Invoke ( void *const InErasedContext, const TPayload &InPayload ) noexcept
    {
        /**
         * INFO: Shared across the call: the callback may drop its own subscription.
         */
        const Lumen::TSharedPtr<Lumen::Runtime::Internal::FScriptCallbackContext> Context =
            *static_cast<const Lumen::TSharedPtr<Lumen::Runtime::Internal::FScriptCallbackContext> *>( InErasedContext );
        if ( Context->bDisabled ) [[unlikely]]
        {
            return;
        }

        const Lumen::Script::FValue Arguments[] = { Lumen::Script::ToValue( InPayload ) };

        const Lumen::Script::TScriptResult<Lumen::Script::FValue> Result = Context->Callback->Call( Arguments );
        if ( not Result ) [[unlikely]]
        {
            Context->bDisabled = true;
            Lumen::Runtime::Internal::LogScriptCallbackFailure( Context->Topic, Result.Error().Message );
        }
    }

    /* */

    static Lumen::Script::TScriptResult<Lumen::Runtime::FScriptSubscription>
    Subscribe ( TBus &InBus,
                const Lumen::FStringView InTopic,
                const Lumen::FStringView InOwner,
                Lumen::TSharedPtr<Lumen::Script::ICallable> InCallback ) noexcept
    {
        if ( not InCallback )
        {
            return Lumen::Script::MakeScriptFailure( Lumen::Script::EScriptErrorCode::InvalidArguments,
                                                     std::format( "{}: expected a function", InTopic ) );
        }
        Lumen::TSharedPtr<Lumen::Runtime::Internal::FScriptCallbackContext> Context =
            Lumen::MakeShared<Lumen::Runtime::Internal::FScriptCallbackContext>();
        Context->Callback = std::move( InCallback );
        Context->Topic    = Lumen::FString( InTopic );

        Lumen::Runtime::FScriptSubscription Result;
        Result.Context =
            Lumen::MakeUnique<Lumen::TSharedPtr<Lumen::Runtime::Internal::FScriptCallbackContext>>( std::move( Context ) );
        Result.Subscription = InBus.Subscribe(
            Lumen::Runtime::TBusEventTopic<TPayload>{ .Name = InTopic },
            Lumen::TDelegateCallback<const TPayload &>{ .Context = Result.Context.Get(), .Function = &TEventScriptCodec::Invoke },
            InOwner, Lumen::Runtime::EBusTopicNeed::Optional );
        return Result;
    }

    /* */

    static Lumen::Script::FValue Schema () noexcept
    {
        return Lumen::Script::DescribeType<TPayload>();
    }

    static constexpr Lumen::Runtime::FBusScriptCodec Value{
        .Contract    = Lumen::Runtime::EBusContract::Event,
        .PayloadType = Lumen::Meta::TypeName<TPayload>(),
        .Subscribe   = &TEventScriptCodec::Subscribe,
        .Schema      = &TEventScriptCodec::Schema,
    };
};

} // namespace

/**
 * Public
 */

template <typename TRequest, typename TReply, typename TBus>
const Lumen::Runtime::FBusScriptCodec *Lumen::Runtime::Internal::RequestScriptCodec () noexcept
{
    if constexpr ( bWithScriptBridge and CScriptPayload<TRequest> )
    {
        if constexpr ( IsScriptReply<TReply>() )
        {
            return &TRequestScriptCodec<TRequest, TReply, TBus>::Value;
        }
        else
        {
            return nullptr;
        }
    }
    else
    {
        return nullptr;
    }
}

/* */

template <typename TPayload, typename TBus>
const Lumen::Runtime::FBusScriptCodec *Lumen::Runtime::Internal::CommandScriptCodec () noexcept
{
    if constexpr ( bWithScriptBridge and CScriptPayload<TPayload> )
    {
        return &TCommandScriptCodec<TPayload, TBus>::Value;
    }
    else
    {
        return nullptr;
    }
}

/* */

template <typename TPayload, typename TBus>
const Lumen::Runtime::FBusScriptCodec *Lumen::Runtime::Internal::EventScriptCodec () noexcept
{
    if constexpr ( bWithScriptBridge and Lumen::Script::CMarshalable<TPayload> )
    {
        return &TEventScriptCodec<TPayload, TBus>::Value;
    }
    else
    {
        return nullptr;
    }
}
