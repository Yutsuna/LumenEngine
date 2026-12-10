/**
 * @file ActorMessage.hpp
 * @brief ActorMessage struct definition.
 */

#pragma once

#include <SceneExport.hpp>

#include <Actor/ActorProtocol.hpp>
#include <Actor/ActorTypes.hpp>
#include <Templates/Optional.hpp>

namespace Lumen
{

inline constexpr SCENE_EXPORT USize FMessageMaxPayloadSize   = MaxActorMessagePayloadSize;
inline constexpr SCENE_EXPORT USize FMessagePayloadAlignment = 16;

/**
 * @struct FMessage
 * @brief Represents a message sent between actors in the Lumen Engine.
 * @details Sized to exactly 128 bytes and aligned to 64 bytes to fit perfectly in 2 CPU cache lines.
 */
struct alignas( 64 ) SCENE_EXPORT FMessage
{
    static constexpr USize MaxPayloadSize   = FMessageMaxPayloadSize;
    static constexpr USize PayloadAlignment = FMessagePayloadAlignment;

    FActorId Sender    = 0ULL;
    FMessageId Type    = InvalidMessageId;
    UInt16 PayloadSize = 0U; /** sizeof(PayloadType) when Make<T> was used, 0 otherwise */
    UInt16 Flags       = 0U;

    /** INFO: mutable because std::start_lifetime_as<const T> requires a const pointer as an asm output */
    alignas( PayloadAlignment ) mutable Byte PayloadData[MaxPayloadSize] = {};

    /**
     * @brief Creates a typed message from a schema-carrying payload; the type identity is the payload schema id.
     * @param InSender The sender of the message.
     * @param InPayload The payload of the message.
     * @return A message carrying the payload schema identity and its payload size.
     */
    template <Concepts::CActorMessage TPayloadType>
        requires( Concepts::CTriviallyCopyablePayload<TPayloadType> and
                  sizeof( TPayloadType ) <= Lumen::FMessageMaxPayloadSize and
                  alignof( TPayloadType ) <= Lumen::FMessagePayloadAlignment )
    [[nodiscard]] static FMessage Make ( FActorId InSender, const TPayloadType &InPayload ) noexcept;

    /**
     * @brief Creates a raw-transport message with an explicit numeric identity for untyped actors and protocol tests.
     * @param InType The type of the message.
     * @param InSender The sender of the message.
     * @param InPayload The payload of the message.
     * @return A message with the given type, sender, and payload.
     */
    template <Concepts::CTriviallyCopyablePayload TPayloadType>
        requires( sizeof( TPayloadType ) <= Lumen::FMessageMaxPayloadSize and
                  alignof( TPayloadType ) <= Lumen::FMessagePayloadAlignment )
    [[nodiscard]] static FMessage Make ( FMessageId InType, FActorId InSender, const TPayloadType &InPayload ) noexcept;

    /**
     * @brief Creates a raw-transport header with an explicit numeric identity and no payload.
     * @param InType The type of the message.
     * @param InSender The sender of the message.
     * @return A message with the given type and sender.
     */
    [[nodiscard]] static FMessage Make ( FMessageId InType, FActorId InSender ) noexcept;

    /**
     * @brief Creates an event message from a schema-carrying event payload; the type identity is the event schema id.
     * @details Event messages share the FMessage transport with actor messages but are never routed to a mailbox:
     *          the world drains them at the phase fence for its consumers (relays).
     */
    template <Concepts::CActorEvent TPayloadType>
        requires( Concepts::CTriviallyCopyablePayload<TPayloadType> and
                  sizeof( TPayloadType ) <= Lumen::FMessageMaxPayloadSize and
                  alignof( TPayloadType ) <= Lumen::FMessagePayloadAlignment )
    [[nodiscard]] static FMessage MakeEvent ( FActorId InSender, const TPayloadType &InPayload ) noexcept;

    /**
     * @brief Copies a raw payload for low-level transport tests; no schema check is performed.
     * @return The payload of the message.
     */
    template <Concepts::CTriviallyCopyablePayload TPayloadType>
        requires( sizeof( TPayloadType ) <= Lumen::FMessageMaxPayloadSize and
                  alignof( TPayloadType ) <= Lumen::FMessagePayloadAlignment )
    [[nodiscard]] TPayloadType GetPayloadUnchecked () const noexcept;

    /**
     * @brief Gets the payload when the message carries this exact schema identity and payload size.
     * @return The payload copy, or an empty optional when identity or size do not match.
     */
    template <Concepts::CActorMessage TPayloadType>
        requires( Concepts::CTriviallyCopyablePayload<TPayloadType> and
                  sizeof( TPayloadType ) <= Lumen::FMessageMaxPayloadSize and
                  alignof( TPayloadType ) <= Lumen::FMessagePayloadAlignment )
    [[nodiscard]] TOptional<TPayloadType> GetPayload () const noexcept;

    /**
     * @brief Gets the payload when the message carries this exact event schema identity and payload size.
     * @return The payload copy, or an empty optional when identity or size do not match.
     */
    template <Concepts::CActorEvent TPayloadType>
        requires( Concepts::CTriviallyCopyablePayload<TPayloadType> and
                  sizeof( TPayloadType ) <= Lumen::FMessageMaxPayloadSize and
                  alignof( TPayloadType ) <= Lumen::FMessagePayloadAlignment )
    [[nodiscard]] TOptional<TPayloadType> GetEvent () const noexcept;
};

static_assert( sizeof( FMessage ) == 128, "FMessage should be exactly 128 bytes." );
static_assert( alignof( FMessage ) == 64, "FMessage should be aligned to 64 bytes." );
static_assert( offsetof( FMessage, PayloadData ) == 32, "PayloadData should be at offset 32." );

} // namespace Lumen

#include "Inline/ActorMessage.inl"
