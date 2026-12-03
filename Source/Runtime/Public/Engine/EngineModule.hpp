/**
 * @file EngineModule.hpp
 * @brief Lumen module base: OnStart wires subscriptions, RAII unsubscribes.
 */

#pragma once

#include <Core/CoreDefinitions.hpp>
#include <Core/CoreTypes.hpp>

#include <Engine/EngineBus.hpp>
#include <Errors/RuntimeError.hpp>
#include <RuntimeExport.hpp>

#include <Services/MulticastDelegate.hpp>
#include <String/StringView.hpp>

namespace Lumen
{

namespace Runtime
{

    /**
     * @class FEngineModule
     * @brief Helpers forward to the bus with the module name as owner;
     *        every Subscribe/Respond is RAII-tracked and dropped on OnStop/destruction.
     */
    class RUNTIME_EXPORT FEngineModule : public FNonCopyable
    {
    public:

        LUMEN_FORCE_INLINE FEngineModule ( FEngineBus &InBus, FStringView InName ) noexcept;
        LUMEN_FORCE_INLINE virtual ~FEngineModule() noexcept;

    public:

        /** @brief Called when the module is started. Wires advertisements, responses and subscriptions. */
        [[nodiscard]] virtual TRuntimeResult<void> OnStart () noexcept = 0;

        /** @brief Called when the module is stopped. Override to clean up, then call FEngineModule::OnStop(). */
        virtual void OnStop () noexcept;

    protected:

        /** @brief Advertises a topic on the bus. */
        template <typename TPayload> void Advertise ( const TBusTopic<TPayload> &InTopic ) noexcept;

        /** @brief Subscribes to a topic on the bus. */
        template <typename TPayload, typename TSelf>
        void Subscribe ( const TBusTopic<TPayload> &InTopic,
                         TSelf *InSelf,
                         void ( TSelf::*InMethod )( const TPayload & ),
                         EBusTopicNeed InNeed = EBusTopicNeed::Required ) noexcept;

        /** @brief Responds to a request topic on the bus. */
        template <typename TRequest, typename TReply, typename TSelf>
        void Respond ( const TBusRequestTopic<TRequest, TReply> &InTopic,
                       TSelf *InSelf,
                       TReply ( TSelf::*InMethod )( const TRequest &InRequest ) ) noexcept;

        /** @brief Publishes a value on a topic on the bus. */
        template <typename TPayload> UInt32 Publish ( const TBusTopic<TPayload> &InTopic, const TPayload &InValue ) noexcept;

        /** @brief Withdraws the retained value of a topic from the bus. */
        template <typename TPayload> void Withdraw ( const TBusTopic<TPayload> &InTopic ) noexcept;

        /** @brief Requests a value from a request topic on the bus. */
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
