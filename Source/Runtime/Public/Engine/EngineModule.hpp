/**
 * @file EngineModule.hpp
 * @brief Runtime provider base with RAII service registrations.
 */

#pragma once

#include <Core/CoreDefinitions.hpp>
#include <Core/CoreTypes.hpp>
#include <String/String.hpp>
#include <String/StringView.hpp>

#include <Engine/EngineBus.hpp>
#include <Errors/RuntimeError.hpp>
#include <Logging/LoggingCategory.hpp>
#include <Services/ConsoleService.hpp>
#include <Services/InputService.hpp>
#include <Services/ServiceOwner.hpp>
#include <Services/Subscription.hpp>
#include <Templates/Vector.hpp>

namespace Lumen
{

template <typename TActorType> class TActorRef;

namespace Runtime
{

    namespace Internal
    {

        /**
         * @struct FModuleBinding
         * @brief Type-erased subscription binding owned by FEngineModule; destroyed on stop, after disconnect.
         */
        struct FModuleBinding
        {
            virtual ~FModuleBinding () noexcept = default;
        };

        /**
         * @struct TModuleBinding
         * @brief {Self, Method} pair erased to a raw context for the bus delegate; owned by the subscribing module.
         */
        template <typename TPayload, typename TSelf> struct TModuleBinding;

        /**
         * @struct TRouteBinding
         * @brief {Actor ref} pair erased to a raw context for command routing; owned by the routing module.
         */
        template <typename TActorType, typename TPayload> struct TRouteBinding;

        /**
         * @struct TButtonBinding
         * @brief {Self, parameter-less method} pair erased for button action topics.
         */
        template <typename TSelf> struct TButtonBinding;

        /** @brief {Self, accessors} of one console variable; owned by the registering module. */
        template <typename TValue, typename TSelf> struct TConsoleVariableBinding;

        /** @brief {Self, handler} of one console command; owned by the registering module. */
        template <typename TArguments, typename TSelf> struct TConsoleCommandBinding;

    } // namespace Internal

    /**
     * @class FEngineModule
     * @brief Tracks every provider registration and detaches it on stop or destruction.
     */
    class FEngineModule : public FNonCopyable
    {
    public:

        /** @brief Uses the module name supplied by the game build definition. */
        explicit FEngineModule ( FEngineBus &InBus ) noexcept;
        FEngineModule ( FEngineBus &InBus, FStringView InName ) noexcept;
        virtual ~FEngineModule () noexcept;

    public:

        /**
         * @brief Starts the provider exactly once and forwards to OnStartImpl.
         * @details A failed OnStartImpl rolls back every tracked registration and stays
         *          retryable; a successful start is latched, and stop is terminal.
         * @return The start result, or InvalidState when restarted after stop.
         */
        [[nodiscard]] TRuntimeResult<void> OnStart () noexcept;

        /**
         * @brief Stops the provider exactly once: OnStopImpl runs first, then every tracked registration is detached.
         */
        void OnStop () noexcept;

        /** @brief The name this module registers under; owned by the module. */
        [[nodiscard]] FStringView GetName () const noexcept;

    protected:

        [[nodiscard]] virtual TRuntimeResult<void> OnStartImpl () noexcept = 0;
        virtual void OnStopImpl () noexcept;

    protected:

        /** @brief Advertises a topic on the bus. */
        template <typename TPayload> void Advertise ( const TBusEventTopic<TPayload> &InTopic ) noexcept;

        /** @brief Advertises a command topic on the bus (declares the commanded surface of this module). */
        template <typename TPayload> void Advertise ( const TBusCommandTopic<TPayload> &InTopic ) noexcept;

        /**
         * @brief Advertises a Latest event topic and publishes its initial value in one call.
         * @details Shorthand for Advertise + Publish: late subscribers replay the initial value
         *          like any retained publication.
         */
        template <typename TPayload>
        void Advertise ( const TBusEventTopic<TPayload> &InTopic, const TPayload &InInitialValue ) noexcept;

        /**
         * @brief Subscribes to an event topic, with the same shape as Respond: Subscribe( Topic, this, &FModule::OnPayload[,
         * Need] ).
         * @details The {self, method} binding is owned by this module and destroyed on stop, after disconnect.
         */
        template <typename TPayload, typename TSelf>
        void Subscribe ( const TBusEventTopic<TPayload> &InTopic,
                         TSelf *InSelf,
                         void ( TSelf::*InMethod )( const TPayload &InPayload ) noexcept,
                         EBusTopicNeed InNeed = EBusTopicNeed::Required ) noexcept;

        /**
         * @brief Subscribes to a command topic, with the same shape as the event Subscribe.
         * @details The {self, method} binding is owned by this module and destroyed on stop, after disconnect.
         */
        template <typename TPayload, typename TSelf>
        void Subscribe ( const TBusCommandTopic<TPayload> &InTopic,
                         TSelf *InSelf,
                         void ( TSelf::*InMethod )( const TPayload &InPayload ) noexcept,
                         EBusTopicNeed InNeed = EBusTopicNeed::Required ) noexcept;

        /**
         * @brief Subscribes to one named axis action, registering its bindings with the Input provider first.
         * @details Registration precedes the bus subscription, so a name collision with different
         *          resolved bindings fails here naming both modules and leaves no subscription
         *          behind. With an Optional need and no Input provider the subscription stays
         *          inert and succeeds. Registrations are released by OnStop/failed-start rollback.
         */
        template <typename TSelf>
        [[nodiscard]] TRuntimeResult<void> Subscribe ( const FInputAxis2DAction &InAction,
                                                       TSelf *InSelf,
                                                       void ( TSelf::*InMethod )( const FInputAxis2D &InAxis ) noexcept,
                                                       EBusTopicNeed InNeed = EBusTopicNeed::Optional ) noexcept;

        /**
         * @brief Subscribes to one named button action (parameter-less handler), registering first.
         * @details Same registration contract as the axis overload; the handler fires on press only.
         */
        template <typename TSelf>
        [[nodiscard]] TRuntimeResult<void> Subscribe ( const FInputButtonAction &InAction,
                                                       TSelf *InSelf,
                                                       void ( TSelf::*InMethod )() noexcept,
                                                       EBusTopicNeed InNeed = EBusTopicNeed::Optional ) noexcept;

        /**
         * @brief Takes exclusive input capture from the Input provider (see Topics::Input).
         * @details Idempotent for the holder; fails naming the holder otherwise, or when no
         *          provider is registered. Released by ReleaseInputCapture, stop and rollback.
         */
        [[nodiscard]] TRuntimeResult<void> CaptureInput () noexcept;

        /** @brief Releases the capture taken by CaptureInput; no-op when this module holds none. */
        void ReleaseInputCapture () noexcept;

        /**
         * @brief Register-first request to a provider that holds state per calling module.
         * @details On success the provider's release topic is remembered and sent once, at stop or
         *          rollback (or at once if the module was stopped during the request). The name of
         *          InReleaseTopic is kept by view and must outlive the module.
         * @return False when degraded (Optional need without a provider).
         */
        template <typename TRequest>
        [[nodiscard]] TRuntimeResult<Bool> RegisterWithProvider ( const TBusRequestTopic<TRequest, TRuntimeResult<void>> &InTopic,
                                                                  const TRequest &InRequest,
                                                                  const TBusCommandTopic<FServiceOwnerRelease> &InReleaseTopic,
                                                                  EBusTopicNeed InNeed ) noexcept;

        /**
         * @brief Exposes a value of this module to the console; no effect without a console provider.
         * @details Values are marshaled through Script; a failed registration (collision) is returned.
         *          Released on stop and rollback.
         */
        template <Script::CMarshalable TValue, typename TSelf>
        [[nodiscard]] TRuntimeResult<void>
        RegisterConsoleVariable ( FStringView InName,
                                  FStringView InHelp,
                                  TSelf *InSelf,
                                  TValue ( TSelf::*InGetter )() const noexcept,
                                  Script::TScriptResult<void> ( TSelf::*InSetter )( const TValue &InValue ) noexcept,
                                  EConsoleFlags InFlags = EConsoleFlags::None ) noexcept;

        /** @brief Read-only overload of RegisterConsoleVariable. */
        template <Script::CMarshalable TValue, typename TSelf>
        [[nodiscard]] TRuntimeResult<void> RegisterConsoleVariable ( FStringView InName,
                                                                     FStringView InHelp,
                                                                     TSelf *InSelf,
                                                                     TValue ( TSelf::*InGetter )() const noexcept,
                                                                     EConsoleFlags InFlags = EConsoleFlags::None ) noexcept;

        /**
         * @brief Exposes a command whose arguments are the fields of the reflected TArguments.
         * @details Tokens bind by "Field=Value" or by position; same contract as the variables.
         */
        template <Meta::CReflected TArguments, typename TSelf>
        [[nodiscard]] TRuntimeResult<void>
        RegisterConsoleCommand ( FStringView InName,
                                 FStringView InHelp,
                                 TSelf *InSelf,
                                 Script::TScriptResult<FString> ( TSelf::*InHandler )( const TArguments &InArguments ) noexcept,
                                 EConsoleFlags InFlags = EConsoleFlags::None ) noexcept;

        /** @brief Takes ownership of a subscription made outside the typed helpers; detached on stop. */
        void AdoptSubscription ( FSubscription InSubscription ) noexcept;

        /**
         * @brief Routes a command topic to one typed actor mailbox: Send journals the payload
         *        to the actor for the next tick, with no pre-validation at routing time.
         * @details Compile error if TActorType does not list TMessage in its Messages. The
         *          binding owns a copy of the typed reference and is destroyed on stop.
         */
        template <typename TMessage, typename TActorType>
        void Route ( const TBusCommandTopic<TMessage> &InTopic,
                     const TActorRef<TActorType> &InActor,
                     EBusTopicNeed InNeed = EBusTopicNeed::Required ) noexcept;

        /**
         * @brief Bridges one actor's events to an event topic, published after the world tick.
         * @details Compile error if TActorType does not list TEvent in its Events. Registering
         *          advertises the topic; a Latest topic replays the cached last event at once.
         *          No publication occurs for a tick that returns an error: absence of an event
         *          never proves the actor emitted nothing (see Topics::World::TickFailed).
         */
        template <typename TActorType, typename TEvent>
        void Relay ( const TActorRef<TActorType> &InActor, const TBusEventTopic<TEvent> &InTopic ) noexcept;

        /**
         * @brief Responds to a request on the bus.
         * @details The handler receives the caller's request context (the issuing module's
         *          name, empty for caller-less bus requests) so services can scope names
         *          and diagnostics by caller; most handlers simply ignore it.
         */
        template <typename TRequest, typename TReply, typename TSelf>
        void Respond ( const TBusRequestTopic<TRequest, TReply> &InTopic,
                       TSelf *InSelf,
                       TReply ( TSelf::*InMethod )( const FBusRequestContext &InContext, const TRequest &InRequest ) ) noexcept;

        /** @brief Publishes a value on a topic on the bus. Publishing implicitly advertises the topic. */
        template <typename TPayload> void Publish ( const TBusEventTopic<TPayload> &InTopic, const TPayload &InValue ) noexcept;

        /** @brief Sends a command on the bus. Sending implicitly advertises the topic; no result is returned. */
        template <typename TPayload> void Send ( const TBusCommandTopic<TPayload> &InTopic, const TPayload &InValue ) noexcept;

        /** @brief Withdraws a topic from the bus. */
        template <typename TPayload> void Withdraw ( const TBusEventTopic<TPayload> &InTopic ) noexcept;

        /** @brief Requests a reply from a topic on the bus. */
        template <typename TRequest, typename TReply>
        [[nodiscard]] TExpected<TReply, EBusError> Request ( const TBusRequestTopic<TRequest, TReply> &InTopic,
                                                             const TRequest &InRequest ) noexcept;

        /**
         * @brief Requests a service reply, flattening transport and service errors into `FRuntimeError`.
         */
        template <typename TRequest, typename TReplyValue, typename EReply>
        [[nodiscard]] TRuntimeResult<TReplyValue>
        CallService ( const TBusRequestTopic<TRequest, TExpected<TReplyValue, EReply>> &InTopic,
                      const TRequest &InRequest ) noexcept;

    private:

        FString NameStorage; /**< Declared first: Log and Name are built from it. */

    protected:

        /** @brief Category owned by the module, named from its single build identity. */
        const FLogCategory Log;
        FEngineBus *Bus = nullptr;
        FStringView Name;

    private:

        friend class FEngineRuntime;

        /**
         * @brief Cuts a never-started module from the bus before it is discarded.
         * @details Its destructor detaches by name, which would drop the registrations of the
         *          live module a rejected duplicate shares that name with.
         */
        void Abandon () noexcept;

        /**
         * @brief Stores a fresh subscription+binding pair, or discards both if the module was
         *        stopped reentrantly while the subscription was being created (retained replay).
         */
        void TrackBinding ( FSubscription InSubscription, TUniquePtr<Internal::FModuleBinding> InBinding ) noexcept;

        /**
         * @brief Creates the erased callback from an owned binding, subscribes it, and tracks both.
         * @details The binding outlives any retained replay inside Bus->Subscribe (owned by the
         *          parameter until TrackBinding stores it) and every later publication, until
         *          OnStop disconnects the subscription and clears the bindings.
         */
        template <typename TBinding, typename TTopic>
        void SubscribeBound ( TUniquePtr<TBinding> InBinding,
                              void ( *InInvoke )( void *, const typename TBinding::FPayload & ) noexcept,
                              const TTopic &InTopic,
                              EBusTopicNeed InNeed ) noexcept;

        /** @brief Registers with the console provider and keeps the binding it was given a pointer to. */
        template <typename TRegistration>
        [[nodiscard]] TRuntimeResult<void>
        RegisterConsoleEntry ( const TBusRequestTopic<TRegistration, TRuntimeResult<void>> &InTopic,
                               const TRegistration &InRegistration,
                               TUniquePtr<Internal::FModuleBinding> InBinding ) noexcept;

        /** @brief Bus failure of a service request, naming the topic. */
        [[nodiscard]] static FRuntimeError MakeTransportError ( FStringView InTopicName, EBusError InError ) noexcept;

        /** @brief Sends one remembered release; no-op when nothing was registered through that topic. */
        void ReleaseProviderRegistration ( FStringView InReleaseTopic ) noexcept;

        /**
         * @brief Sends every remembered release, in registration order.
         * @details Called from OnStop (after disconnect) and from the failed-start rollback, always
         *          before Detach; dropped silently when the provider is already gone.
         */
        void ReleaseProviderRegistrations () noexcept;

        TVector<FSubscription> Subscriptions;
        TVector<TUniquePtr<Internal::FModuleBinding>> Bindings;
        TVector<FStringView> PendingReleaseTopics; /**< Distinct release command topics still owed. */
        Bool bStarted = false;
        Bool bStopped = false;
    };

} // namespace Runtime

} // namespace Lumen

#include "Inline/EngineModule.inl"
#include "Inline/EngineModuleConsole.inl"
