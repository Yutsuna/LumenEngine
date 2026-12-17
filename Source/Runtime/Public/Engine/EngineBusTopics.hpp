/**
 * @file EngineBusTopics.hpp
 * @brief The vocabulary of the bus: topic keys, their contracts and the request identity.
 */

#pragma once

#include <Core/CoreTypes.hpp>

#include <String/StringView.hpp>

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

} // namespace Runtime

} // namespace Lumen
