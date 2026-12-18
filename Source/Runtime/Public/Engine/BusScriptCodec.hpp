/**
 * @file BusScriptCodec.hpp
 * @brief The type-erased bridge through which a bus topic is called, sent or observed by name.
 * @details The bus installs one on each topic whose payloads are marshalable, when its owner registers
 *          it: nothing is exposed by hand. LUMEN_WITH_SCRIPT_BRIDGE=0 installs none.
 */

#pragma once

#include <Core/CoreTypes.hpp>

#include <Engine/EngineBusTopics.hpp>
#include <Errors/RuntimeErrorConversion.hpp>

#include <Memory/SharedPtr.hpp>
#include <Memory/UniquePtr.hpp>

#include <Script/ScriptSchema.hpp>

#include <Services/MulticastDelegate.hpp>
#include <Services/Subscription.hpp>

#include <RuntimeExport.hpp>

#if not defined( LUMEN_WITH_SCRIPT_BRIDGE )
    #define LUMEN_WITH_SCRIPT_BRIDGE 1
#endif

namespace Lumen
{

namespace Runtime
{

    class FEngineBus;

    /** @brief Whether the engine is compiled with script bridge support. */
    inline constexpr Bool bWithScriptBridge = LUMEN_WITH_SCRIPT_BRIDGE != 0;

    /**
     * @enum EBusContract
     * @brief Which of the three bus contracts a topic follows, hence which codec entry it has.
     */
    enum class EBusContract : UInt8
    {
        Event,
        Command,
        Request,
    };

    namespace Internal
    {

        /**
         * @struct FScriptCallbackContext
         * @brief What a by-name subscription points to: the script function of one subscriber.
         */
        struct FScriptCallbackContext
        {
            TSharedPtr<Script::ICallable> Callback;
            FString Topic;
            Bool bDisabled = false; /**< Raised once: never called again, so a broken per-frame callback costs nothing. */
        };

        /** @brief Says which subscription ended: a callback that fails is not called again. */
        RUNTIME_EXPORT void LogScriptCallbackFailure ( FStringView InTopic, FStringView InMessage ) noexcept;

    } // namespace Internal

    /**
     * @struct FScriptSubscription
     * @brief A by-name event subscription; destroying it disconnects, then drops the context.
     */
    struct FScriptSubscription final
    {
        /**
         * INFO: The delegate points to the shared pointer, so that a running callback can share the
         *       context and outlive its own unsubscription.
         */
        TUniquePtr<TSharedPtr<Internal::FScriptCallbackContext>> Context;
        FSubscription Subscription; /**< Declared last: disconnected before the context dies. */
    };

    /**
     * @struct FBusScriptCodec
     * @brief Entry points of one topic; only those of its contract are set.
     */
    struct FBusScriptCodec final
    {
        EBusContract Contract = EBusContract::Event;
        FStringView PayloadType{};
        FStringView ReplyType{}; /**< Requests only: what a successful request returns. */

        Script::TScriptResult<Script::FValue> ( *Request )( FEngineBus &InBus,
                                                            FStringView InTopic,
                                                            const FBusRequestContext &InContext,
                                                            const Script::FValue &InPayload,
                                                            Script::FCallArena &InArena ) noexcept = nullptr;

        Script::TScriptResult<void> ( *Send )( FEngineBus &InBus,
                                               FStringView InTopic,
                                               const Script::FValue &InPayload,
                                               Script::FCallArena &InArena ) noexcept = nullptr;

        Script::TScriptResult<FScriptSubscription> ( *Subscribe )( FEngineBus &InBus,
                                                                   FStringView InTopic,
                                                                   FStringView InOwner,
                                                                   TSharedPtr<Script::ICallable> InCallback ) noexcept = nullptr;

        Script::FValue ( *Schema )() noexcept = nullptr; /**< Of the payload (Script::DescribeType). */
    };

    /**
     * @struct FBusScriptTopic
     * @brief One entry of FEngineBus::ListScriptTopics.
     */
    struct FBusScriptTopic final
    {
        FString Name;
        const FBusScriptCodec *Codec = nullptr;
    };

    namespace Internal
    {

        /**
         * INFO: TBus is always FEngineBus. It is a parameter so that the calls into the bus stay
         *       dependent: the bus includes this header to install codecs, before its own definition.
         */

        /** @return The codec of a request topic, or null when its payload or reply is native-only. */
        template <typename TRequest, typename TReply, typename TBus>
        [[nodiscard]] const FBusScriptCodec *RequestScriptCodec () noexcept;

        /** @return The codec of a command topic, or null when its payload is native-only. */
        template <typename TPayload, typename TBus> [[nodiscard]] const FBusScriptCodec *CommandScriptCodec () noexcept;

        /** @return The codec of an event topic, or null when its payload is native-only. */
        template <typename TPayload, typename TBus> [[nodiscard]] const FBusScriptCodec *EventScriptCodec () noexcept;

    } // namespace Internal

} // namespace Runtime

} // namespace Lumen

#include "Inline/BusScriptCodec.inl"
