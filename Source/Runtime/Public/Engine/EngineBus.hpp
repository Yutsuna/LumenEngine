/**
 * @file EngineBus.hpp
 * @brief Communication channel of the Engine Runtime layer: typed topics, subscriptions and requests.
 */

#pragma once

#include <Core/CoreTypes.hpp>
#include <Core/NonCopyable.hpp>

#include <Memory/UniquePtr.hpp>
#include <String/StringView.hpp>
#include <Templates/Expected.hpp>
#include <Templates/Optional.hpp>

#include <Services/MulticastDelegate.hpp>

#include <RuntimeExport.hpp>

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
        None,   /**< Event: only values published after Subscribe are delivered. */
        Latest, /**< State: the last value is replayed inside Subscribe until it is withdrawn. */
    };

    /**
     * @enum EBusTopicNeed
     * @brief Whether a subscription without any publisher is a wiring error.
     */
    enum class EBusTopicNeed : UInt8
    {
        Required, /**< Validate() fails when nobody advertises the topic. */
        Optional, /**< The publisher may legitimately not exist. */
    };

    /**
     * @enum EBusError
     * @brief Runtime failures of a request.
     */
    enum class EBusError : UInt8
    {
        NoResponder,     /**< Nobody responds on this request topic. */
        PayloadMismatch, /**< The same topic name is used with two different payload types. */
    };

    /**
     * @struct FBusWiringError
     * @brief Names the module and the topic of the first inconsistency found by Validate().
     */
    struct FBusWiringError
    {
        FStringView Message;
    };

    /**
     * @struct TBusTopic
     * @brief Typed key of a publish/subscribe channel. Identity is the name; the payload type is checked.
     */
    template <typename TPayload> struct TBusTopic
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
     * @struct FBusFrameTick
     * @brief Payload of every Frame.* topic.
     */
    struct FBusFrameTick
    {
        Float64 DeltaSeconds = 0.0;
        Float64 Alpha        = 0.0;
    };

    /** @struct FBusExitRequested @brief Published by the application provider; the loop subscribes and stops. */
    struct FBusExitRequested
    {
    };

    namespace Internal
    {

        template <typename TPayload> [[nodiscard]] const void *GetBusTypeToken () noexcept
        {
            static const UInt8 Token = 0U;
            return &Token;
        }

        /** @brief Type-erased per-topic bookkeeping; the typed part lives in TBusTopicState. */
        struct FBusTopic
        {
            virtual ~FBusTopic () noexcept = default;

            const void *TypeToken        = nullptr;
            EBusTopicRetention Retention = EBusTopicRetention::None;
            Bool bPayloadMismatch        = false;
            TVector<FStringView> Advertisers;
            TVector<FStringView> RequiredOwners;
        };

        template <typename TPayload> struct TBusTopicState final : FBusTopic
        {
            TMulticastDelegate<const TPayload &> Subscribers{ 8ULL };
            TOptional<TPayload> Retained;
        };

        /** @brief Type-erased responder slot; the typed callable lives in TBusRequestState. */
        struct FBusRequest
        {
            virtual ~FBusRequest () noexcept                                             = default;
            virtual void Invoke ( const void *InRequest, void *OutReply ) const noexcept = 0;

            const void *RequestToken = nullptr;
            const void *ReplyToken   = nullptr;
            FStringView Owner;
            TVector<FStringView> ExtraResponders;
            Bool bActive          = false;
            Bool bPayloadMismatch = false;
        };

    } // namespace Internal

    /**
     * @namespace Topics
     * @brief Frame phases. The engine publishes them in this order, once per frame.
     *
     * Order inside one phase is subscription order. If two modules of the same phase depend on each
     * other, they need two phases, and that decision is visible here rather than in a hidden enum.
     */
    namespace Topics
    {

        namespace Frame
        {

            /** @brief Frame input topic. */
            inline constexpr TBusTopic<FBusFrameTick> Input{ .Name = "Frame.Input" };

            /** @brief Frame update topic. */
            inline constexpr TBusTopic<FBusFrameTick> Update{ .Name = "Frame.Update" };

            /** @brief Frame prerender topic. */
            inline constexpr TBusTopic<FBusFrameTick> PreRender{ .Name = "Frame.PreRender" };

        } // namespace Frame

        namespace Engine
        {

            /** @brief Engine exit requested topic. */
            inline constexpr TBusTopic<FBusExitRequested> ExitRequested{ .Name = "Engine.ExitRequested" };

        } // namespace Engine

    } // namespace Topics

    /**
     * @class FEngineBus
     * @brief Game-thread bus. Registration never fails; every inconsistency is reported by Validate().
     *
     * Delivery is synchronous. Payload references (and views inside them) are valid only for the duration
     * of the callback. A Publish issued from a handler is delivered depth-first. Debug builds assert that
     * a published topic was Advertised; release builds skip the check.
     */
    class RUNTIME_EXPORT FEngineBus final : public FNonCopyable
    {
    public:

        FEngineBus () noexcept;
        ~FEngineBus () noexcept;

    public:

        /** @brief Declares that InOwner publishes InTopic. Required before Publish in debug builds. */
        template <typename TPayload> void Advertise ( const TBusTopic<TPayload> &InTopic, FStringView InOwner ) noexcept;

        /** @brief Returns the number of receivers. Retains the value first when Retention == Latest. */
        template <typename TPayload> UInt32 Publish ( const TBusTopic<TPayload> &InTopic, const TPayload &InValue ) noexcept;

        /** @brief Drops the retained value of a Latest topic. Subscribers are not notified; publish an event for that. */
        template <typename TPayload> void Withdraw ( const TBusTopic<TPayload> &InTopic ) noexcept;

        /** @brief RAII: the returned FSubscription unsubscribes on reset/destruction. InOwner names the module for Validate(). */
        template <typename TPayload, typename TCallback>
        [[nodiscard]] FSubscription Subscribe ( const TBusTopic<TPayload> &InTopic,
                                                TCallback &&InHandler,
                                                FStringView InOwner,
                                                EBusTopicNeed InNeed = EBusTopicNeed::Required ) noexcept;

        /** @brief RAII, same contract. A second responder on the same topic is rejected by Validate(). */
        template <typename TRequest, typename TReply, typename TCallback>
        [[nodiscard]] FSubscription
        Respond ( const TBusRequestTopic<TRequest, TReply> &InTopic, TCallback &&InHandler, FStringView InOwner ) noexcept;

        /** @brief Transport failures live in EBusError; domain failures stay inside TReply. */
        template <typename TRequest, typename TReply>
        [[nodiscard]] TExpected<TReply, EBusError> Request ( const TBusRequestTopic<TRequest, TReply> &InTopic,
                                                             const TRequest &InRequest ) noexcept;

    public:

        /**
         * @brief Drops every advertisement, response and wiring record registered by InOwner.
         *        Subscriptions are RAII (FSubscription); FEngineModule resets them before calling Detach.
         */
        void Detach ( FStringView InOwner ) noexcept;

        /**
         * @brief Called once after every OnStart:
         *        Required subscription without publisher, two responders, payload mismatch.
         */
        [[nodiscard]] TExpected<void, FBusWiringError> Validate () const noexcept;

    private:

        template <typename TPayload>
        Internal::TBusTopicState<TPayload> *EnsureTopic ( const TBusTopic<TPayload> &InTopic ) noexcept;

        Internal::FBusTopic *FindTopic ( FStringView InName ) noexcept;
        const Internal::FBusTopic *FindTopic ( FStringView InName ) const noexcept;
        void InsertTopic ( FStringView InName, TUniquePtr<Internal::FBusTopic> InTopic ) noexcept;

        Internal::FBusRequest *FindRequest ( FStringView InName ) noexcept;
        void InsertRequest ( FStringView InName, TUniquePtr<Internal::FBusRequest> InRequest ) noexcept;
        void ClearResponder ( FStringView InName, FStringView InOwner ) noexcept;

        /** @brief Debug-only assert hook used by Publish in the .inl; compiled out in release. */
        void DebugCheckAdvertised ( FStringView InTopicName ) const noexcept;

    private:

        struct FEngineBusState;
        TUniquePtr<FEngineBusState> State;
    };

} // namespace Runtime

} // namespace Lumen

#include "Inline/EngineBus.inl"
