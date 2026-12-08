/**
 * @file EngineModule.hpp
 * @brief Runtime provider base with RAII service registrations.
 */

#pragma once

#include <Core/CoreDefinitions.hpp>
#include <Core/CoreTypes.hpp>
#include <String/StringView.hpp>

#include <Engine/EngineBus.hpp>
#include <Errors/RuntimeError.hpp>
#include <Services/Subscription.hpp>

namespace Lumen
{

namespace Runtime
{

    /**
     * @class FEngineModule
     * @brief Tracks every provider registration and detaches it on stop or destruction.
     */
    class FEngineModule : public FNonCopyable
    {
    public:

        FEngineModule ( FEngineBus &InBus, FStringView InName ) noexcept;
        virtual ~FEngineModule () noexcept;

    public:

        /**
         * @brief Starts the provider exactly once and forwards to OnStartImpl.
         * @return The start result, or InvalidState when restarted after stop.
         */
        [[nodiscard]] TRuntimeResult<void> OnStart () noexcept;

        /**
         * @brief Stops the provider exactly once: OnStopImpl runs first, then every tracked registration is detached.
         */
        void OnStop () noexcept;

    protected:

        [[nodiscard]] virtual TRuntimeResult<void> OnStartImpl () noexcept = 0;
        virtual void OnStopImpl () noexcept;

    protected:

        /** @brief Advertises a topic on the bus. */
        template <typename TPayload> void Advertise ( const TBusTopic<TPayload> &InTopic ) noexcept;

        /** @brief Subscribes to a topic on the bus. */
        template <auto InMethod, typename TPayload, typename TSelf>
        void
        Subscribe ( const TBusTopic<TPayload> &InTopic, TSelf *InSelf, EBusTopicNeed InNeed = EBusTopicNeed::Required ) noexcept;

        /** @brief Responds to a request on the bus. */
        template <typename TRequest, typename TReply, typename TSelf>
        void Respond ( const TBusRequestTopic<TRequest, TReply> &InTopic,
                       TSelf *InSelf,
                       TReply ( TSelf::*InMethod )( const TRequest &InRequest ) ) noexcept;

        /** @brief Publishes a value on a topic on the bus. */
        template <typename TPayload> void Publish ( const TBusTopic<TPayload> &InTopic, const TPayload &InValue ) noexcept;

        /** @brief Withdraws a topic from the bus. */
        template <typename TPayload> void Withdraw ( const TBusTopic<TPayload> &InTopic ) noexcept;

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

    protected:

        FEngineBus *Bus = nullptr;
        FStringView Name;

    private:

        TVector<FSubscription> Subscriptions;
        Bool bStarted = false;
        Bool bStopped = false;
    };

} // namespace Runtime

} // namespace Lumen

#include "Inline/EngineModule.inl"
