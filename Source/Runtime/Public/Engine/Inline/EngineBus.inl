/**
 * @file EngineBus.inl
 * @brief Inline implementation of the FEngineBus templates, on top of one TMulticastDelegate per topic name.
 */

#pragma once

#include <Engine/EngineBus.hpp>

#include <Concepts/IsVoid.hpp>

/**
 * Internal
 */

namespace Lumen
{

namespace Runtime
{

    /**
     * Internal
     */

    namespace Internal
    {

        /**
         * Bus Request State
         */

        template <typename TRequest, typename TReply, typename TCallback> struct TBusRequestState final : FBusRequest
        {
            std::decay_t<TCallback> Callback;

            explicit TBusRequestState ( TCallback InCallback ) noexcept : Callback( std::move( InCallback ) )
            {
                /* */
            }

            void Invoke ( const void *InRequest, void *OutReply ) const noexcept override
            {
                if constexpr ( Concepts::CIsVoid<TReply> )
                {
                    Callback( *static_cast<const TRequest *>( InRequest ) );
                }
                else
                {
                    ::new ( OutReply ) TReply( Callback( *static_cast<const TRequest *>( InRequest ) ) );
                }
            }
        };

    } // namespace Internal

    /**
     * Public
     */

    template <typename TPayload> void FEngineBus::Advertise ( const TBusTopic<TPayload> &InTopic, FStringView InOwner ) noexcept
    {
        if ( Internal::TBusTopicState<TPayload> *Topic = EnsureTopic( InTopic ) ) [[likely]]
        {
            Topic->Advertisers.push_back( InOwner );
        }
    }

    /* */

    template <typename TPayload>
    UInt32 FEngineBus::Publish ( const TBusTopic<TPayload> &InTopic, const TPayload &InValue ) noexcept
    {
        DebugCheckAdvertised( InTopic.Name );
        Internal::TBusTopicState<TPayload> *Topic = EnsureTopic( InTopic );

        if ( not Topic ) [[unlikely]]
        {
            return 0U;
        }

        /**
         * INFO: Retained values are only updated for Latest retention topics.
         */
        if ( Topic->Retention == EBusTopicRetention::Latest )
        {
            Topic->Retained = InValue;
        }

        return Topic->Subscribers.Broadcast( InValue );
    }

    /* */

    template <typename TPayload> void FEngineBus::Withdraw ( const TBusTopic<TPayload> &InTopic ) noexcept
    {
        if ( Internal::TBusTopicState<TPayload> *Topic = EnsureTopic( InTopic ) )
        {
            Topic->Retained.Reset();
        }
    }

    /* */

    template <typename TPayload, typename TCallback>
    FSubscription FEngineBus::Subscribe ( const TBusTopic<TPayload> &InTopic,
                                          TCallback &&InHandler,
                                          FStringView InOwner,
                                          EBusTopicNeed InNeed ) noexcept
    {
        Internal::TBusTopicState<TPayload> *Topic = EnsureTopic( InTopic );

        if ( not Topic ) [[unlikely]]
        {
            return {};
        }

        /**
         * INFO: Required owners are only tracked for Required topics.
         */
        if ( InNeed == EBusTopicNeed::Required )
        {
            Topic->RequiredOwners.push_back( InOwner );
        }

        /**
         * INFO: Retained values are only delivered for Latest retention topics.
         */
        if ( Topic->Retention == EBusTopicRetention::Latest && Topic->Retained.IsSet() )
        {
            InHandler( *Topic->Retained );
        }

        return Topic->Subscribers.Subscribe( std::forward<TCallback>( InHandler ) );
    }

    /* */

    template <typename TRequest, typename TReply, typename TCallback>
    FSubscription
    FEngineBus::Respond ( const TBusRequestTopic<TRequest, TReply> &InTopic, TCallback &&InHandler, FStringView InOwner ) noexcept
    {
        const void *ReqToken = GetBusTypeToken<TRequest>();
        const void *RepToken = GetBusTypeToken<TReply>();

        if ( Internal::FBusRequest *Existing = FindRequest( InTopic.Name ) )
        {

            /**
             * INFO: Existing requests are reused to avoid allocations; payload mismatch flags it as invalid.
             */

            if ( Existing->RequestToken != ReqToken or Existing->ReplyToken != RepToken )
            {
                Existing->bPayloadMismatch = true;
            }

            else if ( Existing->bActive )
            {
                Existing->ExtraResponders.push_back( InOwner ); ///< First responder wins; Validate() reports the duplicate.
            }

            return FSubscription( [] ()
            {
            } );
        }

        /**
         * INFO: Otherwise, allocate a new request state and insert it into the bus.
         */

        auto NewRequest =
            MakeUnique<Internal::TBusRequestState<TRequest, TReply, TCallback>>( std::forward<TCallback>( InHandler ) );
        NewRequest->RequestToken = ReqToken;
        NewRequest->ReplyToken   = RepToken;
        NewRequest->Owner        = InOwner;
        NewRequest->bActive      = true;

        InsertRequest( InTopic.Name, std::move( NewRequest ) );
        return FSubscription( [this, Name = InTopic.Name, InOwner] () noexcept -> void
        {
            ClearResponder( Name, InOwner );
        } );
    }

    /* */

    template <typename TRequest, typename TReply>
    TExpected<TReply, EBusError> FEngineBus::Request ( const TBusRequestTopic<TRequest, TReply> &InTopic,
                                                       const TRequest &InRequest ) noexcept
    {
        Internal::FBusRequest *Entry = FindRequest( InTopic.Name );

        if ( not Entry or not Entry->bActive ) [[unlikely]]
        {
            return MakeUnexpected( EBusError::NoResponder );
        }

        if ( Entry->bPayloadMismatch or Entry->RequestToken != GetBusTypeToken<TRequest>() ||
             Entry->ReplyToken != GetBusTypeToken<TReply>() ) [[unlikely]]
        {
            return MakeUnexpected( EBusError::PayloadMismatch );
        }

        if constexpr ( Concepts::CIsVoid<TReply> )
        {
            Entry->Invoke( &InRequest, nullptr );
            return {};
        }
        else
        {
            /**
             * INFO: Otherwise, allocate a buffer for the reply and invoke the request.
             */
            alignas( TReply ) UInt8 Storage[sizeof( TReply )];
            Entry->Invoke( &InRequest, Storage );

            TReply *Value = reinterpret_cast<TReply *>( Storage );
            TExpected<TReply, EBusError> Result( std::move( *Value ) );

            /**
             * INFO: Destroy the reply value and return the result.
             */
            Value->~TReply();
            return Result;
        }
    }

    /**
     * Private
     */

    template <typename TPayload>
    Internal::TBusTopicState<TPayload> *FEngineBus::EnsureTopic ( const TBusTopic<TPayload> &InTopic ) noexcept
    {
        const void *Token = GetBusTypeToken<TPayload>();

        /**
         * INFO: If the topic already exists, check that the payload type matches.
         */
        if ( Internal::FBusTopic *Existing = FindTopic( InTopic.Name ) )
        {
            if ( Existing->TypeToken != Token )
            {
                Existing->bPayloadMismatch = true;
                return nullptr;
            }
            return static_cast<Internal::TBusTopicState<TPayload> *>( Existing );
        }

        /**
         * INFO: Otherwise, create a new topic.
         */

        TUniquePtr<Internal::TBusTopicState<TPayload>> NewTopic = MakeUnique<Internal::TBusTopicState<TPayload>>();
        NewTopic->TypeToken                                     = Token;
        NewTopic->Retention                                     = InTopic.Retention;
        Internal::TBusTopicState<TPayload> *Ptr                 = NewTopic.Get();

        InsertTopic( InTopic.Name, std::move( NewTopic ) );
        return Ptr;
    }

} // namespace Runtime

} // namespace Lumen
