/**
 * @file EngineBus.hpp
 * @brief Typed game-thread topics, subscriptions and requests used by Runtime services.
 */

#pragma once

#include <Core/CoreTypes.hpp>
#include <Core/NonCopyable.hpp>

#include <Memory/UniquePtr.hpp>

#include <String/String.hpp>
#include <String/StringView.hpp>

#include <Templates/Expected.hpp>
#include <Templates/Optional.hpp>

#include <RuntimeExport.hpp>
#include <Services/MulticastDelegate.hpp>

namespace Lumen
{

namespace Runtime
{

    /**
     * @enum EBusTopicRetention
     * @brief Whether a late subscriber receives the last published value when it subscribes.
     */
    enum class EBusTopicRetention : UInt8
    {
        None,
        Latest,
    };

    /**
     * @enum EBusTopicNeed
     * @brief Whether a subscription without any publisher is a wiring error.
     */
    enum class EBusTopicNeed : UInt8
    {
        Required,
        Optional,
    };

    /**
     * @enum EBusError
     * @brief Transport failures of a request.
     */
    enum class EBusError : UInt8
    {
        NoResponder,
        PayloadMismatch,
    };

    /**
     * @struct FBusWiringError
     * @brief Owns the first inconsistency found by Validate().
     */
    struct FBusWiringError
    {
        FString Message;
    };

    /**
     * @struct TBusTopic
     * @brief Typed key of a publish/subscribe channel.
     */
    template <typename TPayload> struct TBusTopic
    {
        using FPayload = TPayload;
        FStringView Name;
        EBusTopicRetention Retention = EBusTopicRetention::None;
    };

    /**
     * @brief Event topic: a published fact or state projection, optionally retained (Latest).
     * @details Migration spelling of TBusTopic; both names denote the same type during the pivot.
     */
    template <typename TPayload> using TBusEventTopic = TBusTopic<TPayload>;

    /**
     * @struct TBusRequestTopic
     * @brief Typed key of a channel with exactly one responder and a synchronous reply.
     */
    template <typename TRequest, typename TReply> struct TBusRequestTopic
    {
        using FRequest = TRequest;
        using FReply   = TReply;
        FStringView Name;
    };

    /**
     * @struct FBusFrameTick
     * @brief Payload of every frame phase topic.
     */
    struct FBusFrameTick
    {
        Float64 DeltaSeconds = 0.0;
        Float64 Alpha        = 0.0;
    };

    /**
     * @struct FBusExitRequested
     * @brief Published when a service requests termination of the Runtime loop.
     */
    struct FBusExitRequested
    {
        /* */
    };

    namespace Internal
    {

        /**
         * @return A token for the given bus topic type.
         * @details The token is a pure function of the type (FHash::TypeHash), never the
         *          address of a function-local static: this header is instantiated in every
         *          module and in the game executable, and each binary would own a distinct
         *          static — the tokens would never compare equal across a DLL boundary.
         */
        template <typename TPayload> [[nodiscard]] UInt64 GetBusTypeToken () noexcept;

        /**
         * @struct FBusTopic
         * @brief Represents a bus topic with a type token and retention policy.
         */
        struct FBusTopic
        {
            virtual ~FBusTopic () noexcept = default;

            UInt64 TypeToken             = 0ULL;
            EBusTopicRetention Retention = EBusTopicRetention::None;
            Bool bPayloadMismatch        = false;
            TVector<FStringView> Advertisers;
            TVector<FStringView> RequiredOwners;
        };

        /**
         * @struct TBusTopicState
         * @brief Represents the state of a bus topic, including subscribers and retained payload.
         */
        template <typename TPayload> struct TBusTopicState final : FBusTopic
        {
            TMulticastDelegate<const TPayload &> Subscribers{ 8ULL };
            TOptional<TPayload> Retained;
        };

        /**
         * @struct FBusRequest
         * @brief Represents a bus request, including the request token, reply token, and owner.
         */
        struct FBusRequest
        {
            virtual ~FBusRequest () noexcept                                                     = default;
            [[nodiscard]] virtual Bool Invoke ( const void *InRequest, void *OutReply ) noexcept = 0;
            [[nodiscard]] virtual Bool HasResponder () const noexcept                            = 0;

        public:

            UInt64 RequestToken = 0ULL;
            UInt64 ReplyToken   = 0ULL;
            FStringView Owner;
            TVector<FStringView> ExtraResponders;
            Bool bPayloadMismatch = false;
            Bool bDetached        = false;
        };

        /**
         * @struct TBusRequestState
         * @brief Represents the state of a bus request, including the callback and request/reply tokens.
         */
        template <typename TRequest, typename TReply, typename TCallback> struct TBusRequestState final : FBusRequest
        {
            using FCallback = std::decay_t<TCallback>;

            explicit TBusRequestState ( TCallback InCallback ) noexcept;

            static void InvokeCallback ( void *InErasedContext, const TRequest &InRequest, TOptional<TReply> &OutReply ) noexcept;
            [[nodiscard]] Bool Invoke ( const void *InRequest, void *OutReply ) noexcept override;

            [[nodiscard]] FSubscription MakeSubscription () noexcept;
            [[nodiscard]] Bool HasResponder () const noexcept override;

        public:

            FCallback Callback;
            TMulticastDelegate<const TRequest &, TOptional<TReply> &> Subscribers{ 1ULL };
        };

        /**
         * @struct TBusRequestState<TRequest, void, TCallback>
         * @brief Represents the state of a bus request with a void reply, including the callback and request token.
         */
        template <typename TRequest, typename TCallback> struct TBusRequestState<TRequest, void, TCallback> final : FBusRequest
        {
            using FCallback = std::decay_t<TCallback>;
            explicit TBusRequestState ( TCallback InCallback ) noexcept;

            static void InvokeCallback ( void *InErasedContext, const TRequest &InRequest ) noexcept;
            [[nodiscard]] Bool Invoke ( const void *InRequest, void *OutReply ) noexcept override;

            [[nodiscard]] FSubscription MakeSubscription () noexcept;
            [[nodiscard]] Bool HasResponder () const noexcept override;

        public:

            FCallback Callback;
            TMulticastDelegate<const TRequest &> Subscribers{ 1ULL };
        };

    } // namespace Internal

} // namespace Runtime

namespace Topics
{
    namespace Frame
    {
        inline constexpr Runtime::TBusEventTopic<Runtime::FBusFrameTick> Input{ .Name = "Frame.Input" };
        inline constexpr Runtime::TBusEventTopic<Runtime::FBusFrameTick> Update{ .Name = "Frame.Update" };
        inline constexpr Runtime::TBusEventTopic<Runtime::FBusFrameTick> PreRender{ .Name = "Frame.PreRender" };
    } // namespace Frame

    namespace Engine
    {
        inline constexpr Runtime::TBusEventTopic<Runtime::FBusExitRequested> ExitRequested{ .Name = "Engine.ExitRequested" };
    } // namespace Engine
} // namespace Topics

namespace Runtime
{
    /**
     * @class FEngineBus
     * @brief Synchronous game-thread service bus with RAII subscriptions and validated wiring.
     */
    class RUNTIME_EXPORT FEngineBus final : public FNonCopyable
    {
    public:

        FEngineBus () noexcept;
        ~FEngineBus () noexcept;

        template <typename TPayload> void Advertise ( const TBusEventTopic<TPayload> &InTopic, FStringView InOwner ) noexcept;
        template <typename TPayload> void Publish ( const TBusEventTopic<TPayload> &InTopic, const TPayload &InValue ) noexcept;
        template <typename TPayload> void Withdraw ( const TBusEventTopic<TPayload> &InTopic ) noexcept;

        template <typename TPayload>
        [[nodiscard]] FSubscription Subscribe ( const TBusEventTopic<TPayload> &InTopic,
                                                const TDelegateCallback<const TPayload &> &InCallback,
                                                FStringView InOwner,
                                                EBusTopicNeed InNeed = EBusTopicNeed::Required ) noexcept;

        template <auto InFunction, typename TPayload, typename TContext>
        [[nodiscard]] FSubscription Subscribe ( const TBusEventTopic<TPayload> &InTopic,
                                                TContext *InContext,
                                                FStringView InOwner,
                                                EBusTopicNeed InNeed = EBusTopicNeed::Required ) noexcept;

        template <typename TRequest, typename TReply, typename TCallback>
        [[nodiscard]] FSubscription
        Respond ( const TBusRequestTopic<TRequest, TReply> &InTopic, TCallback &&InHandler, FStringView InOwner ) noexcept;

        template <typename TRequest, typename TReply>
        [[nodiscard]] TExpected<TReply, EBusError> Request ( const TBusRequestTopic<TRequest, TReply> &InTopic,
                                                             const TRequest &InRequest ) noexcept;

        void Detach ( FStringView InOwner ) noexcept;
        [[nodiscard]] TExpected<void, FBusWiringError> Validate () const noexcept;

    private:

        template <typename TPayload>
        Internal::TBusTopicState<TPayload> *EnsureTopic ( const TBusEventTopic<TPayload> &InTopic ) noexcept;

        Internal::FBusTopic *FindTopic ( FStringView InName ) noexcept;
        const Internal::FBusTopic *FindTopic ( FStringView InName ) const noexcept;
        void InsertTopic ( FStringView InName, TUniquePtr<Internal::FBusTopic> InTopic ) noexcept;
        Internal::FBusRequest *FindRequest ( FStringView InName ) noexcept;
        void InsertRequest ( FStringView InName, TUniquePtr<Internal::FBusRequest> InRequest ) noexcept;
        void DebugCheckAdvertised ( FStringView InTopicName ) const noexcept;

    private:

        struct FEngineBusState;
        TUniquePtr<FEngineBusState> State;
    };

} // namespace Runtime

} // namespace Lumen

#include "Inline/EngineBus.inl"
