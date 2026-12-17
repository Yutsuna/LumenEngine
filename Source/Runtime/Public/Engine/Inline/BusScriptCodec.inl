/**
 * @file BusScriptCodec.inl
 * @brief Typed entry points behind FBusScriptCodec.
 */

#pragma once

#include <Engine/BusScriptCodec.hpp>

#include <Concepts/IsVoid.hpp>

#include <Meta/Reflection.hpp>

#include <format>

/**
 * Private
 */

namespace Lumen
{

namespace Runtime
{

    namespace Internal
    {

        /** @brief What a script can hand to C++: default constructed, then filled. */
        template <typename TValue>
        concept CScriptPayload = Script::CMarshalable<TValue> and std::is_default_constructible_v<TValue>;

        /** @brief A reply carrying its own failure, TExpected-like. */
        template <typename TReply>
        concept CExpectedReply = requires( TReply &InReply ) {
            InReply.Error();
            static_cast<Bool>( InReply );
        };

        /** @brief Whether a reply reaches scripts: nothing, a marshalable value, or a TExpected of either. */
        template <typename TReply> [[nodiscard]] consteval Bool IsScriptReply () noexcept
        {
            if constexpr ( Concepts::CIsVoid<TReply> )
            {
                return true;
            }
            else if constexpr ( CExpectedReply<TReply> )
            {
                return IsScriptReply<std::remove_cvref_t<decltype( *std::declval<TReply &>() )>>();
            }
            else
            {
                return Script::CMarshalable<TReply>;
            }
        }

        /* */

        /** @brief Engine errors reach scripts directly or through FRuntimeError. */
        template <typename TError> [[nodiscard]] Script::FScriptError ToScriptError ( TError &&InError ) noexcept
        {
            using FBare = std::remove_cvref_t<TError>;
            const Lumen::Internal::TErrorTag<Script::FScriptError> ScriptTag{};

            if constexpr ( Concepts::CSameAs<FBare, Script::FScriptError> )
            {
                return std::forward<TError>( InError );
            }
            else if constexpr ( Concepts::CSameAs<FBare, FRuntimeError> )
            {
                return ConvertError( ScriptTag, std::forward<TError>( InError ) );
            }
            else
            {
                return ConvertError(
                    ScriptTag, ConvertError( Lumen::Internal::TErrorTag<FRuntimeError>{}, std::forward<TError>( InError ) ) );
            }
        }

        /* */

        template <typename TReply> [[nodiscard]] Script::TScriptResult<Script::FValue> MarshalReply ( TReply &&InReply ) noexcept
        {
            using FBare = std::remove_cvref_t<TReply>;

            if constexpr ( CExpectedReply<FBare> )
            {
                if ( not InReply )
                {
                    return MakeUnexpected( ToScriptError( std::move( InReply.Error() ) ) );
                }
                if constexpr ( Concepts::CIsVoid<std::remove_cvref_t<decltype( *InReply )>> )
                {
                    return Script::FValue::MakeNull();
                }
                else
                {
                    return Script::TakeValue( std::move( *InReply ) );
                }
            }
            else
            {
                return Script::TakeValue( std::move( InReply ) );
            }
        }

        /* */

        /** @brief A null payload means "all defaults", so a topic can be called without "{}". */
        template <CScriptPayload TPayload>
        [[nodiscard]] Script::TScriptResult<TPayload> ReadPayload ( const Script::FValue &InPayload,
                                                                    Script::FCallArena &InArena ) noexcept
        {
            if ( InPayload.Kind == Parser::EValueKind::Null )
            {
                return TPayload{};
            }
            return Script::FromValue<TPayload>( InPayload, InArena );
        }

        /* */

        [[nodiscard]] inline Script::FScriptError MakeUnavailableTopic ( const FStringView InTopic,
                                                                         const FStringView InReason ) noexcept
        {
            return Script::FScriptError{ .Code    = Script::EScriptErrorCode::Unavailable,
                                         .Message = std::format( "{}: {}", InTopic, InReason ) };
        }

        /* */

        template <typename TRequest, typename TReply, typename TBus> struct TRequestScriptCodec
        {
            [[nodiscard]] static Script::TScriptResult<Script::FValue> Request ( FEngineBus &InBus,
                                                                                 const FStringView InTopic,
                                                                                 const FBusRequestContext &InContext,
                                                                                 const Script::FValue &InPayload,
                                                                                 Script::FCallArena &InArena ) noexcept
            {
                LUMEN_EXPECT( Payload, ReadPayload<TRequest>( InPayload, InArena ) );
                auto Reply = static_cast<TBus &>( InBus ).Request( TBusRequestTopic<TRequest, TReply>{ .Name = InTopic }, Payload,
                                                                   InContext );
                if ( not Reply )
                {
                    return MakeUnexpected( MakeUnavailableTopic( InTopic, "no responder" ) );
                }
                if constexpr ( Concepts::CIsVoid<TReply> )
                {
                    return Script::FValue::MakeNull();
                }
                else
                {
                    return MarshalReply( std::move( *Reply ) );
                }
            }

            /* */

            [[nodiscard]] static Script::FValue Schema () noexcept
            {
                return Script::DescribeType<TRequest>();
            }

            static constexpr FBusScriptCodec Value{
                .Contract    = EBusContract::Request,
                .PayloadType = Meta::TypeName<TRequest>(),
                .ReplyType   = Meta::TypeName<TReply>(),
                .Request     = &TRequestScriptCodec::Request,
                .Schema      = &TRequestScriptCodec::Schema,
            };
        };

        /* */

        template <typename TPayload, typename TBus> struct TCommandScriptCodec
        {
            [[nodiscard]] static Script::TScriptResult<void> Send ( FEngineBus &InBus,
                                                                    const FStringView InTopic,
                                                                    const Script::FValue &InPayload,
                                                                    Script::FCallArena &InArena ) noexcept
            {
                LUMEN_EXPECT( Payload, ReadPayload<TPayload>( InPayload, InArena ) );
                TBus &Bus            = static_cast<TBus &>( InBus );
                const UInt64 Dropped = Bus.GetDroppedCommandCount( InTopic );
                Bus.Send( TBusCommandTopic<TPayload>{ .Name = InTopic }, Payload );
                if ( Bus.GetDroppedCommandCount( InTopic ) != Dropped )
                {
                    return MakeUnexpected( MakeUnavailableTopic( InTopic, "no subscriber, command dropped" ) );
                }
                return {};
            }

            /* */

            [[nodiscard]] static Script::FValue Schema () noexcept
            {
                return Script::DescribeType<TPayload>();
            }

            static constexpr FBusScriptCodec Value{
                .Contract    = EBusContract::Command,
                .PayloadType = Meta::TypeName<TPayload>(),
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
                const TSharedPtr<FScriptCallbackContext> Context =
                    *static_cast<const TSharedPtr<FScriptCallbackContext> *>( InErasedContext );
                const Script::FValue Arguments[] = { Script::ToValue( InPayload ) };

                const Script::TScriptResult<Script::FValue> Result = Context->Callback->Call( Arguments );
                if ( not Result and not Context->bFailureLogged ) [[unlikely]]
                {
                    Context->bFailureLogged = true;
                    LogScriptCallbackFailure( Context->Topic, Result.Error().Message );
                }
            }

            /* */

            [[nodiscard]] static Script::TScriptResult<FScriptSubscription>
            Subscribe ( FEngineBus &InBus,
                        const FStringView InTopic,
                        const FStringView InOwner,
                        TSharedPtr<Script::ICallable> InCallback ) noexcept
            {
                if ( not InCallback )
                {
                    return MakeUnexpected( Script::FScriptError{ .Code    = Script::EScriptErrorCode::InvalidArguments,
                                                                 .Message = std::format( "{}: expected a function", InTopic ) } );
                }
                TSharedPtr<FScriptCallbackContext> Context = MakeShared<FScriptCallbackContext>();
                Context->Callback                          = std::move( InCallback );
                Context->Topic                             = FString( InTopic );

                FScriptSubscription Result;
                Result.Context      = MakeUnique<TSharedPtr<FScriptCallbackContext>>( std::move( Context ) );
                Result.Subscription = static_cast<TBus &>( InBus ).Subscribe(
                    TBusEventTopic<TPayload>{ .Name = InTopic },
                    TDelegateCallback<const TPayload &>{ .Context  = Result.Context.Get(),
                                                         .Function = &TEventScriptCodec::Invoke },
                    InOwner, EBusTopicNeed::Optional );
                return Result;
            }

            /* */

            [[nodiscard]] static Script::FValue Schema () noexcept
            {
                return Script::DescribeType<TPayload>();
            }

            static constexpr FBusScriptCodec Value{
                .Contract    = EBusContract::Event,
                .PayloadType = Meta::TypeName<TPayload>(),
                .Subscribe   = &TEventScriptCodec::Subscribe,
                .Schema      = &TEventScriptCodec::Schema,
            };
        };

    } // namespace Internal

} // namespace Runtime

} // namespace Lumen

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
    if constexpr ( bWithScriptBridge and Script::CMarshalable<TPayload> )
    {
        return &TEventScriptCodec<TPayload, TBus>::Value;
    }
    else
    {
        return nullptr;
    }
}
