/**
 * @file EngineModule.hpp
 * @brief Private Runtime provider base with RAII service registrations.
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

        [[nodiscard]] virtual TRuntimeResult<void> OnStart () noexcept = 0;
        virtual void OnStop () noexcept;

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
        template <typename TPayload> UInt32 Publish ( const TBusTopic<TPayload> &InTopic, const TPayload &InValue ) noexcept;

        /** @brief Withdraws a topic from the bus. */
        template <typename TPayload> void Withdraw ( const TBusTopic<TPayload> &InTopic ) noexcept;

        /** @brief Requests a reply from a topic on the bus. */
        template <typename TRequest, typename TReply>
        [[nodiscard]] TExpected<TReply, EBusError> Request ( const TBusRequestTopic<TRequest, TReply> &InTopic,
                                                             const TRequest &InRequest ) noexcept;

    protected:

        FEngineBus *Bus = nullptr;
        FStringView Name;

    private:

        TVector<FSubscription> Subscriptions;
    };

} // namespace Runtime

} // namespace Lumen

#include "Inline/EngineModule.inl"
