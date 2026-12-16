/**
 * @file EngineBus.hpp
 * @brief Typed game-thread topics, subscriptions and requests used by Runtime services.
 */

#pragma once

#include <Core/CoreTypes.hpp>
#include <Core/NonCopyable.hpp>

#include <Memory/Span.hpp>
#include <Memory/UniquePtr.hpp>

#include <String/String.hpp>
#include <String/StringView.hpp>
#include <Templates/Hash.hpp>

#include <Templates/Expected.hpp>
#include <Templates/Optional.hpp>

#include <RuntimeExport.hpp>
#include <Services/MulticastDelegate.hpp>

namespace Lumen
{

struct FMessage;

template <typename TActorType> class TActorRef;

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
     * @struct TBusEventTopic
     * @brief Typed key of a published fact or state projection, optionally retained (Latest).
     */
    template <typename TPayload> struct TBusEventTopic
    {
        using FPayload = TPayload;
        FStringView Name;
        EBusTopicRetention Retention = EBusTopicRetention::None;
    };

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
     * @struct TBusCommandTopic
     * @brief Typed key of a fire-and-forget intention channel: no reply, no retention.
     * @details Send delivers synchronously on the game thread; acceptance is observed through
     *          events, never through a return value. There is deliberately no retention field:
     *          asking for Latest on a command does not compile.
     */
    template <typename TPayload> struct TBusCommandTopic
    {
        using FPayload = TPayload;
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
     * @brief Sent when a service requests termination of the Runtime loop.
     */
    struct FBusExitRequested
    {
        /* */
    };

    /**
     * @struct FBusRequestContext
     * @brief Identity of the module issuing one synchronous request.
     * @details Passed explicitly to the responder on every dispatch (never stored on the
     *          bus), so nested requests from inside a handler keep their own caller. An
     *          empty caller marks a caller-less request (direct bus use in tests and tools);
     *          services that scope names by caller reject it with a precise error.
     */
    struct FBusRequestContext final
    {
        FStringView Caller;
    };

    namespace Internal
    {

        /**
         * @return A token for the given bus topic type.
         * @details The token is a pure function of the type (FHash::TypeHash), never the
         *          address of a function-local static: this header is instantiated in every
         *          module and in the game executable, and each binary would own a distinct
         *          static: the tokens would never compare equal across a DLL boundary.
         */
        template <typename TPayload> [[nodiscard]] UInt64 GetBusTypeToken () noexcept;

        /** @brief Trampoline from an erased delegate callback to a typed member function pointer. */
        template <auto InFunction, typename TPayload, typename TContext>
        void InvokeBusFunction ( void *InContext, const TPayload &InPayload ) noexcept;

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
            FString MismatchOwner; /**< Last owner that raised the mismatch; its detach clears it. */
            TVector<FStringView> Advertisers;
            TVector<FStringView> RequiredOwners;

            /**
             * INFO: Command drop accounting; unused on event topics, which retain or ignore silently.
             */
            UInt64 DroppedCommandCount = 0ULL;
            Bool bNoSubscriberLogged   = false;
        };

        /**
         * @struct TBusTopicState
         * @brief Represents the state of a bus topic, including subscribers and retained payload.
         */
        template <typename TPayload> struct TBusTopicState final : FBusTopic
        {
            using FPayload = TPayload;

            TMulticastDelegate<const TPayload &> Subscribers{ 8ULL };
            TOptional<TPayload> Retained;
        };

        /**
         * @struct TBusCommandTopicState
         * @brief Represents the state of a command topic, including its subscribers.
         */
        template <typename TPayload> struct TBusCommandTopicState final : FBusTopic
        {
            using FPayload = TPayload;

            TMulticastDelegate<const TPayload &> Subscribers{ 8ULL };
        };

        /**
         * @struct FRelayBinding
         * @brief Type-erased relay publisher: converts one drained actor event and publishes it on its topic.
         */
        struct FRelayBinding
        {
            virtual ~FRelayBinding () noexcept                                   = default;
            virtual void PublishEvent ( const FMessage &InEvent ) const noexcept = 0;
        };

        /**
         * @struct FRelayEntry
         * @brief One registered actor-event to event-topic bridge, owned by the bus until owner detach.
         * @details Actor and event identities are plain 64-bit values here: FActorId is a generational
         *          UInt64 and FMessageId a UInt64, so the bus needs no Scene types for its registry.
         *          The entry is tombstoned (bDetached), never erased, while a dispatch is running.
         */
        struct FRelayEntry
        {
            FString Owner;
            FString TopicName;
            UInt64 WorldId               = 0ULL;
            UInt64 ActorId               = 0ULL;
            UInt64 EventId               = 0ULL;
            EBusTopicRetention Retention = EBusTopicRetention::None;
            Bool bDetached               = false;
            TUniquePtr<FRelayBinding> Binding;
        };

        /**
         * @struct TRelayBinding
         * @brief Relay binding owning one event topic; defined in EngineBus.inl.
         */
        template <typename TEvent> struct TRelayBinding;

        /**
         * @struct FActorEventCacheKey
         * @brief Slot/event identity of one Latest-cache entry (the slot is recycled across generations).
         */
        struct FActorEventCacheKey
        {
            UInt32 SlotIndex = 0U;
            UInt64 EventId   = 0ULL;

            Bool operator==( const FActorEventCacheKey & ) const noexcept = default;
        };

        /**
         * @struct FBusRequest
         * @brief Represents a bus request, including the request token, reply token, and owner.
         */
        struct FBusRequest
        {
            virtual ~FBusRequest () noexcept = default;
            [[nodiscard]] virtual Bool
            Invoke ( const void *InRequest, void *OutReply, const FBusRequestContext &InContext ) noexcept = 0;
            [[nodiscard]] virtual Bool HasResponder () const noexcept                                      = 0;

        public:

            UInt64 RequestToken = 0ULL;
            UInt64 ReplyToken   = 0ULL;
            FString Owner; /**< Owned: the entry outlives a detached responder. */
            TVector<FStringView> ExtraResponders;
            FString MismatchOwner;
            Bool bPayloadMismatch = false;
            Bool bDetached        = false;
            UInt32 DispatchDepth  = 0U;
        };

        /**
         * @struct TBusRequestState
         * @brief Represents the state of a bus request, including the callback and request/reply tokens.
         */
        template <typename TRequest, typename TReply, typename TCallback> struct TBusRequestState final : FBusRequest
        {
            using FCallback = std::decay_t<TCallback>;

            explicit TBusRequestState ( TCallback InCallback ) noexcept;

            static void InvokeCallback ( void *InErasedContext,
                                         const FBusRequestContext &InContext,
                                         const TRequest &InRequest,
                                         TOptional<TReply> &OutReply ) noexcept;
            [[nodiscard]] Bool
            Invoke ( const void *InRequest, void *OutReply, const FBusRequestContext &InContext ) noexcept override;

            [[nodiscard]] FSubscription MakeSubscription () noexcept;
            [[nodiscard]] Bool HasResponder () const noexcept override;

        public:

            FCallback Callback;
            TMulticastDelegate<const FBusRequestContext &, const TRequest &, TOptional<TReply> &> Subscribers{ 1ULL };
        };

        /**
         * @struct TBusRequestState<TRequest, void, TCallback>
         * @brief Represents the state of a bus request with a void reply, including the callback and request token.
         */
        template <typename TRequest, typename TCallback> struct TBusRequestState<TRequest, void, TCallback> final : FBusRequest
        {
            using FCallback = std::decay_t<TCallback>;
            explicit TBusRequestState ( TCallback InCallback ) noexcept;

            static void
            InvokeCallback ( void *InErasedContext, const FBusRequestContext &InContext, const TRequest &InRequest ) noexcept;
            [[nodiscard]] Bool
            Invoke ( const void *InRequest, void *OutReply, const FBusRequestContext &InContext ) noexcept override;

            [[nodiscard]] FSubscription MakeSubscription () noexcept;
            [[nodiscard]] Bool HasResponder () const noexcept override;

        public:

            FCallback Callback;
            TMulticastDelegate<const FBusRequestContext &, const TRequest &> Subscribers{ 1ULL };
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
        inline constexpr Runtime::TBusCommandTopic<Runtime::FBusExitRequested> ExitRequested{ .Name = "Engine.ExitRequested" };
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
        template <typename TPayload> void Advertise ( const TBusCommandTopic<TPayload> &InTopic, FStringView InOwner ) noexcept;
        template <typename TPayload> void Publish ( const TBusEventTopic<TPayload> &InTopic, const TPayload &InValue ) noexcept;
        template <typename TPayload> void Send ( const TBusCommandTopic<TPayload> &InTopic, const TPayload &InValue ) noexcept;
        template <typename TPayload> void Withdraw ( const TBusEventTopic<TPayload> &InTopic ) noexcept;

        /** @return The number of commands dropped for want of a subscriber on this topic (0 when unknown). */
        [[nodiscard]] UInt64 GetDroppedCommandCount ( FStringView InName ) const noexcept;

        /**
         * @brief Bridges one actor's events to an event topic, published after the world tick.
         * @details Compile error if TActorType does not list TEvent in its Events. Registering
         *          advertises the topic and activates that world's Latest cache; for a Latest
         *          topic the cached last event is replayed synchronously in the caller's stack.
         */
        template <typename TActorType, typename TEvent>
        void Relay ( const TActorRef<TActorType> &InActor, const TBusEventTopic<TEvent> &InTopic, FStringView InOwner ) noexcept;

        /**
         * @brief Feeds one world's drained actor events to the Latest caches and the registered relays.
         * @details Called by the world provider on the game thread after a successful tick (and
         *          after the ingress journal clear). Game-thread affinity is contractual in every
         *          build configuration, exactly as for every bus publication: concurrent dispatch
         *          from worker threads is unsupported. Not reentrant: a nested call drops its drain
         *          with a terminal log instead of corrupting the running dispatch.
         */
        void DispatchActorEvents ( UInt64 InWorldId, TSpan<const FMessage> InEvents ) noexcept;

        /** @brief Registers the bounded Latest-event cache of one world (provider control operation). */
        void RegisterActorEventCache ( UInt64 InWorldId, USize InCapacity ) noexcept;

        /** @brief Drops the Latest-event cache of one retired or closed world. */
        void UnregisterActorEventCache ( UInt64 InWorldId ) noexcept;

        /** @brief Removes every relay entry of one world (tombstoned while a dispatch is running). */
        void PurgeRelaysForWorld ( UInt64 InWorldId ) noexcept;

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

        template <typename TPayload>
        [[nodiscard]] FSubscription Subscribe ( const TBusCommandTopic<TPayload> &InTopic,
                                                const TDelegateCallback<const TPayload &> &InCallback,
                                                FStringView InOwner,
                                                EBusTopicNeed InNeed = EBusTopicNeed::Required ) noexcept;

        template <auto InFunction, typename TPayload, typename TContext>
        [[nodiscard]] FSubscription Subscribe ( const TBusCommandTopic<TPayload> &InTopic,
                                                TContext *InContext,
                                                FStringView InOwner,
                                                EBusTopicNeed InNeed = EBusTopicNeed::Required ) noexcept;

        template <typename TRequest, typename TReply, typename TCallback>
        [[nodiscard]] FSubscription
        Respond ( const TBusRequestTopic<TRequest, TReply> &InTopic, TCallback &&InHandler, FStringView InOwner ) noexcept;

        template <typename TRequest, typename TReply>
        [[nodiscard]] TExpected<TReply, EBusError> Request ( const TBusRequestTopic<TRequest, TReply> &InTopic,
                                                             const TRequest &InRequest,
                                                             const FBusRequestContext &InContext = {} ) noexcept;

        void Detach ( FStringView InOwner ) noexcept;

        /**
         * @brief Reports the first wiring inconsistency.
         * @param InOwner Restricts the check to what this owner declared (live module attach);
         *                empty checks the whole graph (startup).
         */
        [[nodiscard]] TExpected<void, FBusWiringError> Validate ( FStringView InOwner = {} ) const noexcept;

    private:

        template <typename TPayload>
        Internal::TBusTopicState<TPayload> *EnsureTopic ( const TBusEventTopic<TPayload> &InTopic,
                                                          FStringView InOwner = {} ) noexcept;

        template <typename TPayload>
        Internal::TBusCommandTopicState<TPayload> *EnsureCommand ( const TBusCommandTopic<TPayload> &InTopic,
                                                                   FStringView InOwner = {} ) noexcept;

        Internal::FBusTopic *FindTopic ( FStringView InName ) noexcept;
        const Internal::FBusTopic *FindTopic ( FStringView InName ) const noexcept;
        void InsertTopic ( FStringView InName, TUniquePtr<Internal::FBusTopic> InTopic ) noexcept;
        Internal::FBusTopic *FindCommand ( FStringView InName ) noexcept;
        const Internal::FBusTopic *FindCommand ( FStringView InName ) const noexcept;
        void InsertCommand ( FStringView InName, TUniquePtr<Internal::FBusTopic> InTopic ) noexcept;
        Internal::FBusRequest *FindRequest ( FStringView InName ) noexcept;
        void InsertRequest ( FStringView InName, TUniquePtr<Internal::FBusRequest> InRequest ) noexcept;
        void EraseRequest ( Internal::FBusRequest *InRequest ) noexcept;
        void DebugCheckAdvertised ( FStringView InTopicName ) const noexcept;

        /**
         * @brief Logs a dropped command with no subscriber at most once until a subscriber arrives.
         * @details The drop counter lives on the topic state so the loss stays observable
         *          (GetDroppedCommandCount) even though the terminal log fires only once.
         */
        void LogCommandDropOnce ( Internal::FBusTopic &InTopic, FStringView InName ) noexcept;
        void AddAdvertiser ( Internal::FBusTopic &InTopic, FStringView InOwner ) noexcept;
        [[nodiscard]] TExpected<void, FBusWiringError> ValidateTopicState ( const Internal::FBusTopic &InTopic,
                                                                            const FString &InName,
                                                                            FStringView InKindLabel,
                                                                            FStringView InRequiredKindLabel,
                                                                            FStringView InOwner ) const noexcept;

        template <typename TState, typename TFind, typename TInsert>
        [[nodiscard]] TState *EnsureChannel ( FStringView InName,
                                              EBusTopicRetention InRetention,
                                              FStringView InOwner,
                                              TFind &&InFind,
                                              TInsert &&InInsert ) noexcept;

        template <typename TPayload>
        [[nodiscard]] const TPayload *GetReplayValue ( const Internal::TBusTopicState<TPayload> *InTopicState ) const noexcept;

        template <typename TState>
        [[nodiscard]] FSubscription SubscribeToState ( TState *InTopicState,
                                                       const TDelegateCallback<const typename TState::FPayload &> &InCallback,
                                                       FStringView InOwner,
                                                       EBusTopicNeed InNeed,
                                                       const typename TState::FPayload *InReplayValue ) noexcept;

        [[nodiscard]] Bool
        HasRelay ( UInt64 InWorldId, UInt64 InActorId, UInt64 InEventId, FStringView InTopicName ) const noexcept;
        Bool InsertRelay ( Internal::FRelayEntry &&InEntry ) noexcept;
        [[nodiscard]] TOptional<FMessage> FindCachedEvent ( UInt64 InWorldId, UInt64 InActorId, UInt64 InEventId ) const noexcept;
        void LogInvalidRelay ( FStringView InOwner ) noexcept;
        void LogDuplicateRelay ( FStringView InOwner, FStringView InTopicName ) noexcept;
        void CompactDetachedRelays () noexcept;
        void BeginRelayPublication () noexcept;
        void EndRelayPublication () noexcept;

    private:

        struct FEngineBusState;
        TUniquePtr<FEngineBusState> State;
    };

} // namespace Runtime

} // namespace Lumen

namespace std
{

template <> struct hash<Lumen::Runtime::Internal::FActorEventCacheKey>
{
    [[nodiscard]] Lumen::USize operator()( const Lumen::Runtime::Internal::FActorEventCacheKey &InKey ) const noexcept;
};

} // namespace std

#include "Inline/EngineBus.inl"
