/**
 * @file EngineBus.cpp
 * @brief Non-template bus storage, wiring validation and owner detach.
 */

#include <Engine/EngineBus.hpp>

#include <Algo/Find.hpp>
#include <Algo/ForEach.hpp>

#include <Templates/Map.hpp>

#include <format>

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

} // namespace

/**
 * Public
 */

struct Lumen::Runtime::FEngineBus::FEngineBusState
{
    struct FTopicEntry
    {
        FString Name;
        TUniquePtr<Internal::FBusTopic> Topic;
    };

    struct FRequestEntry
    {
        FString Name;
        TUniquePtr<Internal::FBusRequest> Request;
    };

    TVector<FTopicEntry> Topics;
    TVector<FRequestEntry> Requests;

    /**
     * INFO: Name indexes over the vectors above, which remain the iteration
     *       order for Validate() and Detach(). Keys own their copy of the
     *       name, so lookups never depend on caller-side name lifetimes.
     */
    TMap<FString, Internal::FBusTopic *, FStringViewHash, std::equal_to<>> TopicIndex;
    TMap<FString, Internal::FBusRequest *, FStringViewHash, std::equal_to<>> RequestIndex;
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
     * INFO: For each topic, remove the owner from the advertisers and required owners.
     */

    Algo::ForEach( State->Topics, [&] ( FEngineBusState::FTopicEntry &Entry )
    {
        RemoveOwner( Entry.Topic->Advertisers, InOwner );
        RemoveOwner( Entry.Topic->RequiredOwners, InOwner );
    } );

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
    } );
}

/* */

Lumen::TExpected<void, Lumen::Runtime::FBusWiringError> Lumen::Runtime::FEngineBus::Validate () const noexcept
{

    /**
     * INFO: For each state topic
     */

    for ( const FEngineBusState::FTopicEntry &Entry : State->Topics )
    {

        const Internal::FBusTopic *Topic = Entry.Topic.Get();

        /**
         * INFO: Validate the topic's payload to ensure it matches the expected type
         */

        if ( Topic->bPayloadMismatch ) [[unlikely]]
        {
            FString Message = std::format( "Topic '{}': payload type mismatch between registrations.", Entry.Name );
            return MakeUnexpected( FBusWiringError{ .Message = std::move( Message ) } );
        }

        /**
         * INFO: Validate the topic's required owners to ensure they are advertised
         */

        if ( not Topic->RequiredOwners.empty() and Topic->Advertisers.empty() ) [[unlikely]]
        {
            FString Message =
                std::format( "Module '{}': Required topic '{}' has no publisher.", Topic->RequiredOwners.front(), Entry.Name );
            return MakeUnexpected( FBusWiringError{ .Message = std::move( Message ) } );
        }
    }

    /**
     * INFO: For each state request
     */

    for ( const FEngineBusState::FRequestEntry &Entry : State->Requests )
    {
        const Internal::FBusRequest *Request = Entry.Request.Get();

        /**
         * INFO: Validate the request's payload to ensure it matches the expected type
         */

        if ( Request->bPayloadMismatch ) [[unlikely]]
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
    return {};
}

/* */

Lumen::Runtime::Internal::FBusTopic *Lumen::Runtime::FEngineBus::FindTopic ( const FStringView InName ) noexcept
{
    const auto Entry = State->TopicIndex.find( InName );
    return Entry != State->TopicIndex.end() ? Entry->second : nullptr;
}

/* */

const Lumen::Runtime::Internal::FBusTopic *Lumen::Runtime::FEngineBus::FindTopic ( const FStringView InName ) const noexcept
{
    const auto Entry = State->TopicIndex.find( InName );
    return Entry != State->TopicIndex.end() ? Entry->second : nullptr;
}

/* */

void Lumen::Runtime::FEngineBus::InsertTopic ( const FStringView InName, TUniquePtr<Internal::FBusTopic> InTopic ) noexcept
{
    State->Topics.emplace_back( FString( InName ), std::move( InTopic ) );
    State->TopicIndex.emplace( State->Topics.back().Name, State->Topics.back().Topic.Get() );
}

/* */

Lumen::Runtime::Internal::FBusRequest *Lumen::Runtime::FEngineBus::FindRequest ( const FStringView InName ) noexcept
{
    const auto Entry = State->RequestIndex.find( InName );
    return Entry != State->RequestIndex.end() ? Entry->second : nullptr;
}

/* */

void Lumen::Runtime::FEngineBus::InsertRequest ( const FStringView InName, TUniquePtr<Internal::FBusRequest> InRequest ) noexcept
{
    State->Requests.emplace_back( FString( InName ), std::move( InRequest ) );
    State->RequestIndex.emplace( State->Requests.back().Name, State->Requests.back().Request.Get() );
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
