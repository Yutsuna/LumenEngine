/**
 * @file EngineBus.cpp
 * @brief Non-template bus storage, wiring validation and owner detach.
 */

#include <Engine/EngineBus.hpp>

#include <Actor/ActorMessage.hpp>
#include <Actor/ActorTypes.hpp>
#include <Algo/Any.hpp>
#include <Algo/Find.hpp>
#include <Algo/ForEach.hpp>

#include <Logging/Logger.hpp>
#include <Memory/Cache.hpp>
#include <Templates/Map.hpp>

#include <format>

LUMEN_LOG_DEFINE_CATEGORY( LogRuntimeBus, "RuntimeBus" );

/**
 * Private
 */

namespace
{

inline void RemoveOwner ( Lumen::TVector<Lumen::FStringView> &InOwners, const Lumen::FStringView InOwner ) noexcept
{
    std::erase_if( InOwners, [InOwner] ( const Lumen::FStringView InOther ) noexcept -> Lumen::Bool
    {
        return InOther == InOwner;
    } );
}

/* */

Lumen::Bool ContainsOwner ( const Lumen::TVector<Lumen::FStringView> &InOwners, const Lumen::FStringView InOwner ) noexcept
{
    return Lumen::Algo::AnyOf( InOwners, [InOwner] ( const Lumen::FStringView InOther ) noexcept -> Lumen::Bool
    {
        return InOther == InOwner;
    } );
}

/* */

/** @brief Lifts the payload mismatch raised by a detaching owner: its registrations are gone. */
template <typename TChannel> void ClearMismatch ( TChannel &InChannel, const Lumen::FStringView InOwner ) noexcept
{
    if ( not InOwner.empty() and InChannel.MismatchOwner == InOwner )
    {
        InChannel.bPayloadMismatch = false;
        InChannel.MismatchOwner.clear();
    }
}

/* */

/** @brief True when a scoped validation (non-empty owner) must look at this channel. */
Lumen::Bool IsDeclaredBy ( const Lumen::Runtime::Internal::FBusTopic &InTopic, const Lumen::FStringView InOwner ) noexcept
{
    return InOwner.empty() or InTopic.MismatchOwner == InOwner or ContainsOwner( InTopic.Advertisers, InOwner ) or
           ContainsOwner( InTopic.RequiredOwners, InOwner );
}

/* */

Lumen::Bool IsDeclaredBy ( const Lumen::Runtime::Internal::FBusRequest &InRequest, const Lumen::FStringView InOwner ) noexcept
{
    return InOwner.empty() or InRequest.Owner == InOwner or InRequest.MismatchOwner == InOwner or
           ContainsOwner( InRequest.ExtraResponders, InOwner );
}

/* */

template <typename TIndexMap> TIndexMap::mapped_type FindInIndex ( TIndexMap &InIndex, const Lumen::FStringView InName ) noexcept
{
    const auto Entry = InIndex.find( InName );
    return Entry != InIndex.end() ? Entry->second : nullptr;
}

/* */

template <typename TIndexMap>
TIndexMap::mapped_type FindInIndex ( const TIndexMap &InIndex, const Lumen::FStringView InName ) noexcept
{
    const auto Entry = InIndex.find( InName );
    return Entry != InIndex.end() ? Entry->second : nullptr;
}

/* */

template <typename TEntries, typename TIndexMap, typename TEntry>
void InsertChannelEntry ( TEntries &InEntries, TIndexMap &InIndex, TEntry &&InEntry ) noexcept
{
    Lumen::Runtime::Internal::FBusTopic *const RawTopic = InEntry.Topic.Get();
    InEntries.emplace_back( std::forward<TEntry>( InEntry ) );
    InIndex.emplace( InEntries.back().Name, RawTopic );
}

/* */

/**
 * @struct FActorEventCacheValue
 * @brief Cached latest event with the full generational FActorId that emitted it.
 * @details Cells are created non-const by UpsertActorEvent, the sole mutator, and never escape
 *          this file (FindCachedEvent copies the message out by value): the const view handed
 *          out by TCache is therefore mutated only through that one owned reference.
 */
struct FActorEventCacheValue
{
    Lumen::UInt64 ActorId = 0ULL;
    Lumen::FMessage Message;
};

/* */

/**
 * @struct FWorldEventCache
 * @brief Bounded per-world Latest-event cache over the Core TCache (own CLOCK eviction and stats).
 * @details Feeding starts at the world's first relay. Eviction is graceful: a live actor that
 *          re-emits re-inserts its cell, so churn can never durably starve the live ones.
 */
struct FWorldEventCache
{
    explicit FWorldEventCache ( const Lumen::USize InCapacity ) noexcept : Cache( InCapacity )
    {
        /* */
    }

    /* */

    Lumen::Bool bActive         = false;
    Lumen::Bool bOverflowLogged = false;
    mutable Lumen::TCache<Lumen::Runtime::Internal::FActorEventCacheKey, FActorEventCacheValue> Cache;
};

/* */

/**
 * @struct FDispatchKey
 * @brief Scratch distinct-key record for the per-dispatch last-occurrence computation.
 */
struct FDispatchKey
{
    Lumen::UInt64 ActorId = 0ULL;
    Lumen::UInt64 EventId = 0ULL;
};

/* */

/** @brief A detached responder keeps its entry but answers nothing. */
Lumen::Bool IsAnswerable ( const Lumen::Runtime::Internal::FBusRequest &InRequest ) noexcept
{
    return not InRequest.bDetached and InRequest.HasResponder();
}

/* */

/** @brief Topics outlive their owners: one nobody advertises or requires any more is neither offered to scripts nor counted. */
Lumen::Bool IsInUse ( const Lumen::Runtime::Internal::FBusTopic &InTopic ) noexcept
{
    return not InTopic.Advertisers.empty() or not InTopic.RequiredOwners.empty();
}

/* */

void UpsertActorEvent ( FWorldEventCache &InCache, const Lumen::FMessage &InEvent ) noexcept
{
    if ( InEvent.Sender == 0ULL ) [[unlikely]]
    {
        return;
    }

    const Lumen::Runtime::Internal::FActorEventCacheKey Key{ .SlotIndex = Lumen::ActorIdSlotIndex( InEvent.Sender ),
                                                             .EventId   = InEvent.Type };

    /**
     * INFO: Latest-wins over an immutable-value cache: cells are created non-const by this
     *       function, never escape it (replay copies the message out by value), and are mutated
     *       only here through the cache's const view. Slot reuse across generations overwrites
     *       the cell in place; replay compares the full FActorId stored beside the message, so a
     *       recycled slot never serves its dead generation's projection.
     */
    if ( const auto Existing = InCache.Cache.Find( Key ) )
    {
        /**
         * WARN: DANGEREOUS const_cast = bad
         * TODO REMOVE
         * Do not use const_cast to remove const qualifier (clang-tidy cppcoreguidelines-pro-type-const-cast)
         */
        FActorEventCacheValue &Cell = const_cast<FActorEventCacheValue &>( **Existing );
        Cell.ActorId                = InEvent.Sender;
        Cell.Message                = InEvent;
        return;
    }

    const auto Inserted = InCache.Cache.Store( Key, Lumen::MakeShared<FActorEventCacheValue>( InEvent.Sender, InEvent ) );
    if ( not Inserted ) [[unlikely]]
    {
        LUMEN_LOG_ERROR( LogRuntimeBus, "Actor event cache insert failed (slot {}, event {}).", Key.SlotIndex, Key.EventId );
    }

    if ( not InCache.bOverflowLogged and InCache.Cache.GetStats().Evictions != 0ULL ) [[unlikely]]
    {
        InCache.bOverflowLogged = true;
        LUMEN_LOG_ERROR( LogRuntimeBus, "Actor event cache overflow: cached events are being evicted (CLOCK)." );
    }
}

} // namespace

/**
 * Public
 */

struct Lumen::Runtime::FEngineBus::FEngineBusState
{
    /**
     * INFO: Event and command channels share one entry shape (both hold an FBusTopic);
     *       requests keep a separate entry because FBusRequest is a different hierarchy.
     */
    struct FChannelEntry
    {
        FString Name;
        TUniquePtr<Internal::FBusTopic> Topic;
    };

    struct FRequestEntry
    {
        FString Name;
        TUniquePtr<Internal::FBusRequest> Request;
    };

    TVector<FChannelEntry> Topics;
    TVector<FRequestEntry> Requests;
    TVector<FChannelEntry> Commands;

    /**
     * INFO: Name indexes over the vectors above, which remain the iteration
     *       order for Validate() and Detach(). Keys own their copy of the
     *       name, so lookups never depend on caller-side name lifetimes.
     */
    TMap<FString, Internal::FBusTopic *, FStringViewHash, std::equal_to<>> TopicIndex;
    TMap<FString, Internal::FBusRequest *, FStringViewHash, std::equal_to<>> RequestIndex;
    TMap<FString, Internal::FBusTopic *, FStringViewHash, std::equal_to<>> CommandIndex;

    /**
     * INFO: Relay registry and per-world Latest caches. Dispatch scratch buffers are
     *       reused across dispatches; the nested-dispatch guard keeps them single-owned.
     */
    TVector<Internal::FRelayEntry> Relays;
    TMap<UInt64, FWorldEventCache> EventCaches;
    TVector<FMessage> DispatchScratch;
    TVector<FDispatchKey> DispatchKeys;
    TVector<UInt8> DispatchLastFlags;
    USize RelayDispatchDepth = 0ULL;
};

/* */

Lumen::Runtime::FEngineBus::FEngineBus () noexcept : State( MakeUnique<FEngineBusState>() )
{
    /* */
}

/* */

Lumen::Runtime::FEngineBus::~FEngineBus () noexcept = default;

/* */

void Lumen::Runtime::FEngineBus::Detach ( const FStringView InOwner ) noexcept
{
    /**
     * INFO: For each event and command channel, remove the owner from the advertisers and required owners.
     */

    const auto RemoveChannelOwner = [InOwner] ( FEngineBusState::FChannelEntry &Entry )
    {
        RemoveOwner( Entry.Topic->Advertisers, InOwner );
        RemoveOwner( Entry.Topic->RequiredOwners, InOwner );
        ClearMismatch( *Entry.Topic, InOwner );
    };
    Algo::ForEach( State->Topics, RemoveChannelOwner );
    Algo::ForEach( State->Commands, RemoveChannelOwner );

    /**
     * INFO: For each request, mark it as detached if the owner matches, and remove the owner from the extra responders.
     */

    Algo::ForEach( State->Requests, [&] ( FEngineBusState::FRequestEntry &Entry )
    {
        if ( Entry.Request->Owner == InOwner )
        {
            Entry.Request->bDetached = true;
        }
        RemoveOwner( Entry.Request->ExtraResponders, InOwner );
        ClearMismatch( *Entry.Request, InOwner );
    } );

    /**
     * INFO: Relay entries of this owner are tombstoned; physical compaction waits until no
     *       dispatch is running so a handler detaching mid-dispatch cannot invalidate it.
     */

    Algo::ForEach( State->Relays, [&] ( Internal::FRelayEntry &Entry )
    {
        if ( Entry.Owner == InOwner )
        {
            Entry.bDetached = true;
        }
    } );
    if ( State->RelayDispatchDepth == 0ULL )
    {
        CompactDetachedRelays();
    }
}

/* */

Lumen::TExpected<void, Lumen::Runtime::FBusWiringError>
Lumen::Runtime::FEngineBus::Validate ( const FStringView InOwner ) const noexcept
{

    /**
     * INFO: For each state topic
     */

    for ( const FEngineBusState::FChannelEntry &Entry : State->Topics )
    {
        if ( auto Result = ValidateTopicState( *Entry.Topic, Entry.Name, "Topic", "topic", InOwner ); not Result ) [[unlikely]]
        {
            return MakeUnexpected( std::move( Result.Error() ) );
        }
    }

    /**
     * INFO: For each state request
     */

    for ( const FEngineBusState::FRequestEntry &Entry : State->Requests )
    {
        const Internal::FBusRequest *Request = Entry.Request.Get();
        if ( not IsDeclaredBy( *Request, InOwner ) )
        {
            continue;
        }

        /**
         * INFO: Validate the request's payload to ensure it matches the expected type
         */

        if ( Request->bPayloadMismatch and ( InOwner.empty() or Request->MismatchOwner == InOwner ) ) [[unlikely]]
        {
            FString Message = std::format( "Request topic '{}': payload type mismatch between registrations.", Entry.Name );
            return MakeUnexpected( FBusWiringError{ .Message = std::move( Message ) } );
        }

        /**
         * INFO: Validate the request's extra responders to ensure they match the expected type
         */

        if ( not Request->ExtraResponders.empty() ) [[unlikely]]
        {
            FString Message = std::format( "Request topic '{}': more than one responder ('{}', '{}').", Entry.Name,
                                           Request->Owner, Request->ExtraResponders.front() );
            return MakeUnexpected( FBusWiringError{ .Message = std::move( Message ) } );
        }
    }

    /**
     * INFO: For each state command topic, mirroring the event checks above.
     */

    for ( const FEngineBusState::FChannelEntry &Entry : State->Commands )
    {
        if ( auto Result = ValidateTopicState( *Entry.Topic, Entry.Name, "Command topic", "command topic", InOwner ); not Result )
            [[unlikely]]
        {
            return MakeUnexpected( std::move( Result.Error() ) );
        }
    }

    /**
     * INFO: A name identifies exactly one channel: the same name registered under two
     *       different contracts (event/command/request) is a wiring error, never a merge.
     */

    const auto Collision = [] ( const FString &InName, const FStringView InKinds ) noexcept
    {
        FString Message = std::format( "Topic '{}': name registered as both {}.", InName, InKinds );
        return MakeUnexpected( FBusWiringError{ .Message = std::move( Message ) } );
    };

    for ( const FEngineBusState::FChannelEntry &Entry : State->Topics )
    {
        const Bool bDeclared = IsDeclaredBy( *Entry.Topic, InOwner );
        if ( const auto Command = State->CommandIndex.find( Entry.Name );
             Command != State->CommandIndex.end() and ( bDeclared or IsDeclaredBy( *Command->second, InOwner ) ) ) [[unlikely]]
        {
            return Collision( Entry.Name, "an event topic and a command topic" );
        }
        if ( const auto Request = State->RequestIndex.find( Entry.Name );
             Request != State->RequestIndex.end() and ( bDeclared or IsDeclaredBy( *Request->second, InOwner ) ) ) [[unlikely]]
        {
            return Collision( Entry.Name, "an event topic and a request topic" );
        }
    }

    for ( const FEngineBusState::FChannelEntry &Entry : State->Commands )
    {
        if ( const auto Request = State->RequestIndex.find( Entry.Name );
             Request != State->RequestIndex.end() and
             ( IsDeclaredBy( *Entry.Topic, InOwner ) or IsDeclaredBy( *Request->second, InOwner ) ) ) [[unlikely]]
        {
            return Collision( Entry.Name, "a command topic and a request topic" );
        }
    }

    return {};
}

/* */

Lumen::Runtime::Internal::FBusTopic *Lumen::Runtime::FEngineBus::FindTopic ( const FStringView InName ) noexcept
{
    return FindInIndex( State->TopicIndex, InName );
}

/* */

const Lumen::Runtime::Internal::FBusTopic *Lumen::Runtime::FEngineBus::FindTopic ( const FStringView InName ) const noexcept
{
    return FindInIndex( State->TopicIndex, InName );
}

/* */

void Lumen::Runtime::FEngineBus::InsertTopic ( const FStringView InName, TUniquePtr<Internal::FBusTopic> InTopic ) noexcept
{
    InsertChannelEntry( State->Topics, State->TopicIndex,
                        FEngineBusState::FChannelEntry{ FString( InName ), std::move( InTopic ) } );
}

/* */

Lumen::Runtime::Internal::FBusRequest *Lumen::Runtime::FEngineBus::FindRequest ( const FStringView InName ) noexcept
{
    return FindInIndex( State->RequestIndex, InName );
}

/* */

void Lumen::Runtime::FEngineBus::InsertRequest ( const FStringView InName, TUniquePtr<Internal::FBusRequest> InRequest ) noexcept
{
    State->Requests.emplace_back( FString( InName ), std::move( InRequest ) );
    State->RequestIndex.emplace( State->Requests.back().Name, State->Requests.back().Request.Get() );
}

/* */

void Lumen::Runtime::FEngineBus::EraseRequest ( Internal::FBusRequest *const InRequest ) noexcept
{
    for ( USize Index = 0ULL; Index < State->Requests.size(); ++Index )
    {
        if ( State->Requests[Index].Request.Get() == InRequest )
        {
            State->RequestIndex.erase( State->Requests[Index].Name );
            State->Requests.erase( State->Requests.begin() + static_cast<ISize>( Index ) );
            return;
        }
    }
}

/* */

Lumen::Runtime::Internal::FBusTopic *Lumen::Runtime::FEngineBus::FindCommand ( const FStringView InName ) noexcept
{
    return FindInIndex( State->CommandIndex, InName );
}

/* */

const Lumen::Runtime::Internal::FBusTopic *Lumen::Runtime::FEngineBus::FindCommand ( const FStringView InName ) const noexcept
{
    return FindInIndex( State->CommandIndex, InName );
}

/* */

void Lumen::Runtime::FEngineBus::InsertCommand ( const FStringView InName, TUniquePtr<Internal::FBusTopic> InTopic ) noexcept
{
    InsertChannelEntry( State->Commands, State->CommandIndex,
                        FEngineBusState::FChannelEntry{ FString( InName ), std::move( InTopic ) } );
}

/* */

const Lumen::Runtime::FBusScriptCodec *Lumen::Runtime::FEngineBus::FindScriptTopic ( const FStringView InName ) const noexcept
{
    if ( const auto Request = State->RequestIndex.find( InName ); Request != State->RequestIndex.end() )
    {
        return IsAnswerable( *Request->second ) ? Request->second->ScriptCodec : nullptr;
    }
    if ( const Internal::FBusTopic *const Command = FindCommand( InName ); Command != nullptr )
    {
        return IsInUse( *Command ) ? Command->ScriptCodec : nullptr;
    }
    const Internal::FBusTopic *const Topic = FindTopic( InName );
    return Topic != nullptr and IsInUse( *Topic ) ? Topic->ScriptCodec : nullptr;
}

/* */

Lumen::TVector<Lumen::Runtime::FBusScriptTopic> Lumen::Runtime::FEngineBus::ListScriptTopics () const noexcept
{
    TVector<FBusScriptTopic> Listed;
    const auto List = [this, &Listed] ( const auto &InEntry ) noexcept
    {
        if ( const FBusScriptCodec *const Codec = FindScriptTopic( InEntry.Name ); Codec != nullptr )
        {
            Listed.push_back( FBusScriptTopic{ .Name = InEntry.Name, .Codec = Codec } );
        }
    };
    Algo::ForEach( State->Requests, List );
    Algo::ForEach( State->Commands, List );
    Algo::ForEach( State->Topics, List );
    return Listed;
}

/* */

void Lumen::Runtime::Internal::LogScriptCallbackFailure ( const FStringView InTopic, const FStringView InMessage ) noexcept
{
    LUMEN_LOG_ERROR( LogRuntimeBus, "Script callback of topic '{}' failed: {}", InTopic, InMessage );
}

/* */

Lumen::UInt64 Lumen::Runtime::FEngineBus::GetDroppedCommandCount ( const FStringView InName ) const noexcept
{
    const Internal::FBusTopic *Topic = FindCommand( InName );
    return Topic ? Topic->DroppedCommandCount : 0ULL;
}

/* */

Lumen::Runtime::FBusStatistics Lumen::Runtime::FEngineBus::GetStatistics () const noexcept
{
    FBusStatistics Statistics;
    TVector<FStringView> Services;

    const auto CountLive = [&Statistics, &Services] ( const FStringView InName ) noexcept
    {
        ++Statistics.TopicCount;
        const FStringView Service = InName.substr( 0ULL, InName.find( '.' ) );
        if ( not ContainsOwner( Services, Service ) )
        {
            Services.push_back( Service );
        }
    };
    const auto CountChannel = [&CountLive] ( const FEngineBusState::FChannelEntry &InEntry ) noexcept
    {
        if ( IsInUse( *InEntry.Topic ) )
        {
            CountLive( InEntry.Name );
        }
    };

    Algo::ForEach( State->Requests, [&CountLive] ( const FEngineBusState::FRequestEntry &InEntry ) noexcept
    {
        if ( IsAnswerable( *InEntry.Request ) )
        {
            CountLive( InEntry.Name );
        }
    } );
    Algo::ForEach( State->Topics, CountChannel );
    Algo::ForEach( State->Commands, [&CountChannel, &Statistics] ( const FEngineBusState::FChannelEntry &InEntry ) noexcept
    {
        CountChannel( InEntry );
        Statistics.DroppedCommandCount += InEntry.Topic->DroppedCommandCount;
    } );

    Statistics.ServiceCount = Services.size();
    return Statistics;
}

/* */

void Lumen::Runtime::FEngineBus::RegisterActorEventCache ( const UInt64 InWorldId, const USize InCapacity ) noexcept
{
    if ( State->EventCaches.contains( InWorldId ) )
    {
        return;
    }

    State->EventCaches.try_emplace( InWorldId, InCapacity );
}

/* */

void Lumen::Runtime::FEngineBus::UnregisterActorEventCache ( const UInt64 InWorldId ) noexcept
{
    State->EventCaches.erase( InWorldId );
}

/* */

void Lumen::Runtime::FEngineBus::PurgeRelaysForWorld ( const UInt64 InWorldId ) noexcept
{
    Algo::ForEach( State->Relays, [InWorldId] ( Internal::FRelayEntry &InEntry ) noexcept
    {
        if ( InEntry.WorldId == InWorldId )
        {
            InEntry.bDetached = true;
        }
    } );
    if ( State->RelayDispatchDepth == 0ULL )
    {
        CompactDetachedRelays();
    }
}

/* */

void Lumen::Runtime::FEngineBus::DispatchActorEvents ( const UInt64 InWorldId, const TSpan<const FMessage> InEvents ) noexcept
{
    if ( InEvents.empty() )
    {
        return;
    }

    /**
     * INFO: Dispatch is not reentrant: a relay subscriber synchronously re-ticking its world
     *       would corrupt the shared scratch buffers, so the nested drain is dropped (and
     *       terminally logged) while the outer dispatch continues on its own copies.
     */
    if ( State->RelayDispatchDepth != 0ULL ) [[unlikely]]
    {
        LUMEN_LOG_ERROR( LogRuntimeBus,
                         "Nested actor-event dispatch dropped: relays must not re-tick their world synchronously." );
        return;
    }

    /**
     * INFO: Pass 1: feed the Latest cache. Only worlds whose cache was activated by a first
     *       relay pay this; the upsert holds no callback, so the span is read directly.
     */
    const auto CacheIt = State->EventCaches.find( InWorldId );
    if ( CacheIt != State->EventCaches.end() and CacheIt->second.bActive )
    {
        for ( const FMessage &Event : InEvents )
        {
            UpsertActorEvent( CacheIt->second, Event );
        }
    }

    /**
     * INFO: No relay for this world: the drain is consumed by the cache alone (or ignored).
     */
    const Bool bAnyRelayForWorld =
        Algo::AnyOf( State->Relays, [InWorldId] ( const Internal::FRelayEntry &InEntry ) noexcept -> Bool
    {
        return not InEntry.bDetached and InEntry.WorldId == InWorldId;
    } );
    if ( not bAnyRelayForWorld )
    {
        return;
    }

    /**
     * INFO: Pass 2: copy the drain before any publication, then precompute, per event, whether
     *       it is the last occurrence of its (actor, event) key in this drain (Latest coalescing).
     */
    State->DispatchScratch.clear();
    State->DispatchScratch.insert( State->DispatchScratch.end(), InEvents.begin(), InEvents.end() );
    const USize EventCount = State->DispatchScratch.size();

    State->DispatchKeys.clear();
    State->DispatchLastFlags.assign( EventCount, 0U );
    for ( USize Index = EventCount; Index > 0ULL; )
    {
        --Index;
        const FMessage &Event = State->DispatchScratch[Index];
        const Bool bSeen      = Algo::AnyOf( State->DispatchKeys, [&Event] ( const FDispatchKey &InKey ) noexcept -> Bool
        {
            return InKey.ActorId == Event.Sender and InKey.EventId == Event.Type;
        } );
        if ( not bSeen )
        {
            State->DispatchKeys.push_back( FDispatchKey{ .ActorId = Event.Sender, .EventId = Event.Type } );
            State->DispatchLastFlags[Index] = 1U;
        }
    }

    /**
     * INFO: Publish in drain order. Entries are re-read by index after every publication
     *       (a handler may append relays, tombstone entries, or unregister caches); entries
     *       appended during this dispatch wait for the next one, like delegate additions.
     */
    const USize RelayLimit = State->Relays.size();
    ++State->RelayDispatchDepth;
    for ( USize EventIndex = 0ULL; EventIndex < EventCount; ++EventIndex )
    {
        const FMessage EventCopy = State->DispatchScratch[EventIndex];
        const Bool bIsLast       = State->DispatchLastFlags[EventIndex] != 0U;

        for ( USize RelayIndex = 0ULL; RelayIndex < RelayLimit and RelayIndex < State->Relays.size(); ++RelayIndex )
        {
            /**
             * INFO: Scalars are extracted by value BEFORE any publication: the entry reference
             *       itself is never touched again after PublishEvent (a handler may append
             *       relays and reallocate the vector), only the heap-stable binding is called.
             */
            const Internal::FRelayEntry &Entry     = State->Relays[RelayIndex];
            const Bool bDetached                   = Entry.bDetached;
            const UInt64 EntryWorldId              = Entry.WorldId;
            const UInt64 EntryActorId              = Entry.ActorId;
            const UInt64 EntryEventId              = Entry.EventId;
            const EBusTopicRetention Retention     = Entry.Retention;
            Internal::FRelayBinding *const Binding = Entry.Binding.Get();

            if ( bDetached or EntryWorldId != InWorldId or EntryActorId != EventCopy.Sender or EntryEventId != EventCopy.Type )
            {
                continue;
            }
            if ( Retention == EBusTopicRetention::Latest and not bIsLast )
            {
                continue;
            }

            Binding->PublishEvent( EventCopy );
        }
    }
    --State->RelayDispatchDepth;

    if ( State->RelayDispatchDepth == 0ULL )
    {
        CompactDetachedRelays();
    }
}

/**
 * Private
 */

/* */

void Lumen::Runtime::FEngineBus::LogCommandDropOnce ( Internal::FBusTopic &InTopic, FStringView InName ) noexcept
{
    if ( not InTopic.bNoSubscriberLogged ) [[unlikely]]
    {
        InTopic.bNoSubscriberLogged = true;
        LUMEN_LOG_ERROR( LogRuntimeBus, "Command topic '{}' sent with no subscriber; command dropped.", InName );
    }
}

/* */

void Lumen::Runtime::FEngineBus::AddAdvertiser ( Internal::FBusTopic &InTopic, FStringView InOwner ) noexcept
{
    /**
     * INFO: Advertising is idempotent per owner: Publish/Send imply Advertise, and a hot
     *       publisher must not grow the advertisers list on every call.
     */
    const Bool bAlreadyAdvertised =
        Algo::AnyOf( InTopic.Advertisers, [InOwner] ( const FStringView InAdvertiser ) noexcept -> Bool
    {
        return InAdvertiser == InOwner;
    } );
    if ( not bAlreadyAdvertised )
    {
        InTopic.Advertisers.push_back( InOwner );
    }
}

/* */

void Lumen::Runtime::FEngineBus::RemoveAdvertiser ( Internal::FBusTopic &InTopic, const FStringView InOwner ) noexcept
{
    RemoveOwner( InTopic.Advertisers, InOwner );
}

/* */

Lumen::TExpected<void, Lumen::Runtime::FBusWiringError>
Lumen::Runtime::FEngineBus::ValidateTopicState ( const Internal::FBusTopic &InTopic,
                                                 const FString &InName,
                                                 const FStringView InKindLabel,
                                                 const FStringView InRequiredKindLabel,
                                                 const FStringView InOwner ) const noexcept
{
    if ( InTopic.bPayloadMismatch and ( InOwner.empty() or InTopic.MismatchOwner == InOwner ) ) [[unlikely]]
    {
        FString Message = std::format( "{} '{}': payload type mismatch between registrations.", InKindLabel, InName );
        return MakeUnexpected( FBusWiringError{ .Message = std::move( Message ) } );
    }

    const Bool bRequired =
        InOwner.empty() ? not InTopic.RequiredOwners.empty() : ContainsOwner( InTopic.RequiredOwners, InOwner );
    if ( bRequired and InTopic.Advertisers.empty() ) [[unlikely]]
    {
        FString Message = std::format( "Module '{}': Required {} '{}' has no publisher.",
                                       InOwner.empty() ? InTopic.RequiredOwners.front() : InOwner, InRequiredKindLabel, InName );
        return MakeUnexpected( FBusWiringError{ .Message = std::move( Message ) } );
    }

    return {};
}

/* */

void Lumen::Runtime::FEngineBus::CompactDetachedRelays () noexcept
{
    std::erase_if( State->Relays, [] ( const Internal::FRelayEntry &InEntry ) noexcept -> Bool
    {
        return InEntry.bDetached;
    } );
}

/* */

Lumen::Bool Lumen::Runtime::FEngineBus::HasRelay ( const UInt64 InWorldId,
                                                   const UInt64 InActorId,
                                                   const UInt64 InEventId,
                                                   const FStringView InTopicName ) const noexcept
{
    return Algo::AnyOf( State->Relays,
                        [InWorldId, InActorId, InEventId, InTopicName] ( const Internal::FRelayEntry &InEntry ) noexcept -> Bool
    {
        return not InEntry.bDetached and InEntry.WorldId == InWorldId and InEntry.ActorId == InActorId and
               InEntry.EventId == InEventId and InEntry.TopicName == InTopicName;
    } );
}

/* */

Lumen::Bool Lumen::Runtime::FEngineBus::InsertRelay ( Internal::FRelayEntry &&InEntry ) noexcept
{
    if ( HasRelay( InEntry.WorldId, InEntry.ActorId, InEntry.EventId, InEntry.TopicName ) )
    {
        return false;
    }

    /**
     * INFO: The first relay of a world activates its Latest cache (sticky): worlds that are
     *       never relayed pay no per-event cache cost. Unknown worlds (bus-level use without
     *       a provider registration) get the bounded default capacity.
     */
    const auto CachePair            = State->EventCaches.try_emplace( InEntry.WorldId, 256ULL );
    CachePair.first->second.bActive = true;

    State->Relays.emplace_back( std::move( InEntry ) );
    return true;
}

/* */

Lumen::TOptional<Lumen::FMessage> Lumen::Runtime::FEngineBus::FindCachedEvent ( const UInt64 InWorldId,
                                                                                const UInt64 InActorId,
                                                                                const UInt64 InEventId ) const noexcept
{
    const auto CacheIt = State->EventCaches.find( InWorldId );
    if ( CacheIt == State->EventCaches.end() or not CacheIt->second.bActive )
    {
        return {};
    }

    const Internal::FActorEventCacheKey Key{ ActorIdSlotIndex( static_cast<FActorId>( InActorId ) ), InEventId };
    const auto Cached = CacheIt->second.Cache.Find( Key );
    if ( not Cached )
    {
        return {};
    }

    const FActorEventCacheValue &Cell = **Cached;

    /**
     * INFO: Exact generational match required: a recycled slot must not replay the dead
     *       incarnation's projection to the new actor addressed by a fresh reference.
     */
    if ( Cell.ActorId != InActorId )
    {
        return {};
    }
    return TOptional<FMessage>( Cell.Message );
}

/* */

void Lumen::Runtime::FEngineBus::LogInvalidRelay ( const FStringView InOwner ) noexcept
{
    LUMEN_LOG_ERROR( LogRuntimeBus, "Relay registration by '{}' rejected: actor reference has no live world transport.",
                     InOwner );
}

/* */

void Lumen::Runtime::FEngineBus::LogDuplicateRelay ( const FStringView InOwner, const FStringView InTopicName ) noexcept
{
    LUMEN_LOG_ERROR( LogRuntimeBus, "Relay registration by '{}' ignored: actor already relayed to topic '{}'.", InOwner,
                     InTopicName );
}

/* */

void Lumen::Runtime::FEngineBus::BeginRelayPublication () noexcept
{
    ++State->RelayDispatchDepth;
}

/* */

void Lumen::Runtime::FEngineBus::EndRelayPublication () noexcept
{
    --State->RelayDispatchDepth;
    if ( State->RelayDispatchDepth == 0ULL )
    {
        CompactDetachedRelays();
    }
}

/* */

void Lumen::Runtime::FEngineBus::DebugCheckAdvertised ( const FStringView InTopicName ) const noexcept
{
#if LUMEN_BUILD_DEBUG
    const Internal::FBusTopic *Topic = FindTopic( InTopicName );
    LUMEN_ASSERT( Topic );
    LUMEN_ASSERT( not Topic->Advertisers.empty() );
#else
    static_cast<void>( InTopicName );
#endif
}
