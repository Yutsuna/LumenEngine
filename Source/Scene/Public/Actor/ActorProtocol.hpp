/**
 * @file ActorProtocol.hpp
 * @brief Stable actor message/event schemas, protocol type lists and the runtime schema registry.
 * @details A message identity is its stable name hashed over 64 bits (FHash::StringHash), never the C++ type:
 *          names survive refactoring, journal replay across builds and future non-C++ emitters. The version is a
 *          hand-bumped layout contract checked against the runtime manifest (name, id, version, sizeof).
 */

#pragma once

#include <SceneExport.hpp>

#include <Concepts/ConvertibleTo.hpp>
#include <Concepts/SameAs.hpp>
#include <Concepts/TriviallyCopyable.hpp>
#include <Core/CoreTypes.hpp>
#include <Core/NonCopyable.hpp>

#include <Memory/Span.hpp>
#include <String/String.hpp>
#include <Templates/Expected.hpp>
#include <Templates/Hash.hpp>
#include <Templates/Vector.hpp>

namespace Lumen
{

/**
 * @typedef FMessageId
 * @brief Stable 64-bit identity of an actor message or event, derived from its schema name.
 */
using FMessageId = UInt64;

/** @brief The reserved invalid message identity; schema registration rejects it. */
inline constexpr SCENE_EXPORT FMessageId InvalidMessageId = 0ULL;

/** @brief Maximum payload size accepted by the actor protocol; FMessage is sized from this single source. */
inline constexpr SCENE_EXPORT USize MaxActorMessagePayloadSize = 96ULL;

/**
 * @struct FMessageSchema
 * @brief Compile-time schema of one actor message: stable name, layout version and derived identity.
 */
struct SCENE_EXPORT FMessageSchema final
{
    FStringView Name;
    UInt64 Version = 0ULL;
    FMessageId Id  = InvalidMessageId;

    constexpr FMessageSchema ( FStringView InName, const UInt64 InVersion ) noexcept;

    constexpr Bool operator==( const FMessageSchema & ) const noexcept = default;
};

/**
 * @struct FEventSchema
 * @brief Compile-time schema of one actor-emitted event: stable name and derived identity.
 * @details Events carry no layout version while they are not replayed from an external journal.
 */
struct SCENE_EXPORT FEventSchema final
{
    FStringView Name;
    FMessageId Id = InvalidMessageId;

    constexpr explicit FEventSchema ( FStringView InName ) noexcept;

    constexpr Bool operator==( const FEventSchema & ) const noexcept = default;
};

/** @brief Declares the MessageSchema member of an actor message payload struct. */
#define LUMEN_ACTOR_MESSAGE( InName, InVersion ) static constexpr ::Lumen::FMessageSchema MessageSchema{ InName, InVersion };

/** @brief Declares the EventName member of an actor event payload struct. */
#define LUMEN_ACTOR_EVENT( InName ) static constexpr ::Lumen::FEventSchema EventName{ InName };

namespace Concepts
{

    /**
     * @concept CActorMessage
     * @brief A payload type carrying a MessageSchema, usable as an actor message through FMessage::Make<T>.
     */
    template <typename TActorMessage>
    concept CActorMessage = requires {
        { TActorMessage::MessageSchema } -> CConvertibleTo<FMessageSchema>;
    };

    /**
     * @concept CActorEvent
     * @brief A payload type carrying an EventName, emittable from a typed actor.
     */
    template <typename TActorEvent>
    concept CActorEvent = requires {
        { TActorEvent::EventName } -> CConvertibleTo<FEventSchema>;
    };

} // namespace Concepts

/**
 * @struct TMessageList
 * @brief Compile-time list of the message types one actor type handles.
 * @details Validates every entry: trivially copyable, within the protocol payload bound and alignment, schema
 *          identity reserved, and no duplicate message identity inside the list.
 */
template <Concepts::CActorMessage... TMessages> struct TMessageList
{
    static constexpr USize Count = sizeof...( TMessages );

private:

    static consteval Bool EntriesAreValid () noexcept;

    static consteval Bool IdentitiesAreUnique () noexcept;

public:

    static_assert( EntriesAreValid(),
                   "TMessageList: every message must be trivially copyable, fit the 96-byte protocol payload bound, "
                   "respect the 16-byte payload alignment and carry a non-reserved schema identity." );
    static_assert( IdentitiesAreUnique(), "TMessageList: duplicate message identity inside one actor message list." );
};

/**
 * @struct TEventList
 * @brief Compile-time list of the event types one actor type may emit.
 */
template <Concepts::CActorEvent... TEvents> struct TEventList
{
    static constexpr USize Count = sizeof...( TEvents );

private:

    static consteval Bool EntriesAreValid () noexcept;

    static consteval Bool IdentitiesAreUnique () noexcept;

public:

    static_assert( EntriesAreValid(),
                   "TEventList: every event must be trivially copyable, fit the 96-byte protocol payload bound, "
                   "respect the 16-byte payload alignment and carry a non-reserved schema identity." );
    static_assert( IdentitiesAreUnique(), "TEventList: duplicate event identity inside one actor event list." );
};

namespace Internal
{

    template <typename TList, typename TMessage> struct TMessageListContains
    {
        static constexpr Bool Value = false;
    };

    /* */

    template <typename TMessage, typename... TMessages> struct TMessageListContains<TMessageList<TMessages...>, TMessage>
    {
        static constexpr Bool Value = ( Concepts::CSameAs<TMessages, TMessage> or ... or false );
    };

    /* */

    template <typename TList, typename TEvent> struct TEventListContains
    {
        static constexpr Bool Value = false;
    };

    /* */

    template <typename TEvent, typename... TEvents> struct TEventListContains<TEventList<TEvents...>, TEvent>
    {
        static constexpr Bool Value = ( Concepts::CSameAs<TEvents, TEvent> or ... or false );
    };

    /* */

    template <typename TActorType, typename TMessage, typename = void> struct TMessageListedImpl
    {
        static constexpr Bool Value = false;
    };

    /* */

    template <typename... TTypes> struct TProtocolVoidOf
    {
        using Type = void;
    };

    /* */

    template <typename TActorType, typename TMessage>
    struct TMessageListedImpl<TActorType, TMessage, typename TProtocolVoidOf<typename TActorType::Messages>::Type>
    {
        static constexpr Bool Value = TMessageListContains<typename TActorType::Messages, TMessage>::Value;
    };

    /* */

    template <typename TActorType, typename TEvent, typename = void> struct TEventListedImpl
    {
        static constexpr Bool Value = false;
    };

    /* */

    template <typename TActorType, typename TEvent>
    struct TEventListedImpl<TActorType, TEvent, typename TProtocolVoidOf<typename TActorType::Events>::Type>
    {
        static constexpr Bool Value = TEventListContains<typename TActorType::Events, TEvent>::Value;
    };

} // namespace Internal

namespace Concepts
{

    /**
     * @concept CMessageListed
     * @brief The actor type declares TMessage in its Messages list.
     */
    template <typename TActorType, typename TMessage>
    concept CMessageListed = Internal::TMessageListedImpl<TActorType, TMessage>::Value;

    /**
     * @concept CEventListed
     * @brief The actor type declares TEvent in its Events list.
     */
    template <typename TActorType, typename TEvent>
    concept CEventListed = Internal::TEventListedImpl<TActorType, TEvent>::Value;

} // namespace Concepts

/**
 * @enum EMessageSchemaError
 * @brief Structured failures accepted by the runtime message schema registry.
 */
enum class EMessageSchemaError : UInt8
{
    DuplicateName,
    HashCollision,
    InvalidId,
    SchemaMismatch,
    CapacityExceeded,
};

/**
 * @struct FMessageSchemaRecord
 * @brief Runtime copy of one message schema, as recorded in a replay manifest.
 * @details The record owns its name storage (FString), so a registry entry never dangles on a caller buffer.
 */
struct SCENE_EXPORT FMessageSchemaRecord final
{
    FString Name;
    FMessageId Id     = InvalidMessageId;
    UInt64 Version    = 0ULL;
    USize PayloadSize = 0ULL;

    /** @brief Builds the manifest record of one message payload type from its compile-time schema. */
    template <Concepts::CActorMessage TMessage> [[nodiscard]] static FMessageSchemaRecord Of ();

    Bool operator==( const FMessageSchemaRecord & ) const noexcept = default;
};

/**
 * @class FMessageSchemaRegistry
 * @brief Control-time registry of message schemas, validating manifests at boot and replay.
 * @details Not thread-safe by contract: registration and validation happen on the composition (game) thread
 *          before any world tick. Storage is reserved once through Reserve() and never grows afterwards.
 */
class SCENE_EXPORT FMessageSchemaRegistry final : public FNonCopyable
{
public:

    FMessageSchemaRegistry () noexcept = default;

    /** @brief Reserves the registration capacity. Control operation, before any registration. */
    void Reserve ( USize InCapacity );

    /** @brief Registers one schema record or returns the structured registration failure. */
    [[nodiscard]] TExpected<void, EMessageSchemaError> Register ( const FMessageSchemaRecord &InRecord ) noexcept;

    /** @brief Checks every expected record against the registered schemas (name, identity, version, payload size). */
    [[nodiscard]] TExpected<void, EMessageSchemaError>
    ValidateManifest ( TSpan<const FMessageSchemaRecord> InExpected ) const noexcept;

    /** @return The number of registered schema records. */
    [[nodiscard]] USize GetCount () const noexcept;

    /** @return The reserved registration capacity. */
    [[nodiscard]] USize GetCapacity () const noexcept;

private:

    TVector<FMessageSchemaRecord> Records;
    USize Capacity = 0ULL;
};

namespace Internal
{

    /** @brief Logs an unknown message identity at most once per (actor type, message) pair; counts actual emissions. */
    SCENE_EXPORT void LogUnknownMessageOnce ( USize InActorTypeId, FMessageId InMessageId ) noexcept;

    /** @brief Logs a rejected payload (size or validity) at most once per (actor type, message) pair. */
    SCENE_EXPORT void LogInvalidMessageOnce ( USize InActorTypeId, FMessageId InMessageId ) noexcept;

    /** @return How many unknown-message log lines were actually emitted (diagnostics and tests). */
    [[nodiscard]] SCENE_EXPORT UInt64 GetUnknownMessageLogCount () noexcept;

    /** @return How many once-only diagnostic keys were dropped because the bounded set overflowed. */
    [[nodiscard]] SCENE_EXPORT UInt64 GetDroppedMessageDiagnosticCount () noexcept;

} // namespace Internal

} // namespace Lumen

#include "Inline/ActorProtocol.inl"
