/**
 * @file EngineBus.cpp
 * @brief Non-template bus storage, wiring validation and owner detach.
 */

#include <Engine/EngineBus.hpp>

#include <Algo/Find.hpp>
#include <Algo/ForEach.hpp>

#include <String/StringView.hpp>

#include <cstdarg>

namespace
{

void RemoveOwner ( Lumen::TVector<Lumen::FStringView> &InOwners, Lumen::FStringView InOwner ) noexcept
{

    std::erase_if( InOwners, [InOwner] ( const Lumen::FStringView InOther ) noexcept -> Lumen::Bool
    {
        return InOther == InOwner;
    } );
}

#if defined( LUMEN_COMPILER_GCC ) or defined( LUMEN_COMPILER_CLANG )
    #define LUMEN_PRINTF_LIKE( fmt, args ) __attribute__( ( format( printf, fmt, args ) ) )
#else
    #define LUMEN_PRINTF_LIKE( fmt, args )
#endif

/** NOLINTNEXTLINE(cert-*,modernize-*) */
void FormatMessageBuffer ( Lumen::AnsiChar *Buffer, Lumen::USize BufferSize, const Lumen::AnsiChar *Format, ... ) noexcept
    LUMEN_PRINTF_LIKE( 3, 4 );

/** NOLINTNEXTLINE(cert-*,modernize-*) */
void FormatMessageBuffer ( Lumen::AnsiChar *Buffer, Lumen::USize BufferSize, const Lumen::AnsiChar *Format, ... ) noexcept
{
    va_list Args; /**< NOLINT(cppcoreguidelines-*) */
    va_start( Args, Format );
    std::vsnprintf( Buffer, BufferSize, Format, Args );
    va_end( Args );
}

} // namespace

/**
 * Engine Bus State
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
};

/**
 * Public
 */

Lumen::Runtime::FEngineBus::FEngineBus () noexcept : State( MakeUnique<FEngineBusState>() )
{
    /* */
}

Lumen::Runtime::FEngineBus::~FEngineBus () noexcept = default;

void Lumen::Runtime::FEngineBus::Detach ( FStringView InOwner ) noexcept
{
    Algo::ForEach( State->Topics, [InOwner] ( FEngineBusState::FTopicEntry &Entry )
    {
        RemoveOwner( Entry.Topic->Advertisers, InOwner );
        RemoveOwner( Entry.Topic->RequiredOwners, InOwner );
    } );

    Algo::ForEach( State->Requests, [InOwner] ( FEngineBusState::FRequestEntry &Entry )
    {
        if ( Entry.Request->Owner == InOwner )
        {
            Entry.Request->bActive = false;
        }
        RemoveOwner( Entry.Request->ExtraResponders, InOwner );
    } );
}

Lumen::TExpected<void, Lumen::Runtime::FBusWiringError> Lumen::Runtime::FEngineBus::Validate () const noexcept
{
    AnsiChar Buffer[512];

    for ( const FEngineBusState::FTopicEntry &Entry : State->Topics )
    {
        const Internal::FBusTopic *Topic = Entry.Topic.Get();

        /**
         * INFO: If the topic has a payload mismatch, return an error.
         */

        if ( Topic->bPayloadMismatch ) [[unlikely]]
        {

            FormatMessageBuffer( /**< NOLINT(cppcoreguidelines-*) */ Buffer, sizeof( Buffer ),
                                 "Topic '%.*s': payload type mismatch between registrations.",
                                 static_cast<Int32>( Entry.Name.size() ), Entry.Name.data() );
            return MakeUnexpected( FBusWiringError{ .Message = Buffer } );
        }

        /**
         * INFO: If the topic has required owners but no advertisers, return an error.
         */

        if ( not Topic->RequiredOwners.empty() and Topic->Advertisers.empty() ) [[unlikely]]
        {
            FormatMessageBuffer( /**< NOLINT(cppcoreguidelines-*) */ Buffer, sizeof( Buffer ),
                                 "Module '%.*s': Required topic '%.*s' has no publisher.",
                                 static_cast<Int32>( Topic->RequiredOwners.front().size() ), Topic->RequiredOwners.front().data(),
                                 static_cast<Int32>( Entry.Name.size() ), Entry.Name.data() );
            return MakeUnexpected( FBusWiringError{ .Message = Buffer } );
        }
    }

    for ( const FEngineBusState::FRequestEntry &Entry : State->Requests )
    {
        const Internal::FBusRequest *Request = Entry.Request.Get();

        /**
         * INFO: Check for payload type mismatch between registrations.
         */

        if ( Request->bPayloadMismatch ) [[unlikely]]
        {
            FormatMessageBuffer( /**< NOLINT(cppcoreguidelines-*) */ Buffer, sizeof( Buffer ),
                                 "Request topic '%.*s': payload type mismatch between registrations.",
                                 static_cast<Int32>( Entry.Name.size() ), Entry.Name.data() );
            return MakeUnexpected( FBusWiringError{ .Message = Buffer } );
        }

        /**
         * INFO: Check for multiple responders on the same request topic.
         */

        if ( not Request->ExtraResponders.empty() ) [[unlikely]]
        {
            FormatMessageBuffer( /**< NOLINT(cppcoreguidelines-*) */
                                 Buffer, sizeof( Buffer ), "Request topic '%.*s': more than one responder ('%.*s', '%.*s').",
                                 static_cast<Int32>( Entry.Name.size() ), Entry.Name.data(),
                                 static_cast<Int32>( Request->Owner.size() ), Request->Owner.data(),
                                 static_cast<Int32>( Request->ExtraResponders.front().size() ),
                                 Request->ExtraResponders.front().data() );
            return MakeUnexpected( FBusWiringError{ .Message = Buffer } );
        }
    }

    return {};
}

/**
 * Private
 */

Lumen::Runtime::Internal::FBusTopic *Lumen::Runtime::FEngineBus::FindTopic ( FStringView InName ) noexcept
{
    return Algo::FindIf( State->Topics.begin(), State->Topics.end(),
                         [InName] ( const FEngineBusState::FTopicEntry &Entry ) noexcept -> Bool
    {
        return Entry.Name == InName;
    } )->Topic.Get();
}

const Lumen::Runtime::Internal::FBusTopic *Lumen::Runtime::FEngineBus::FindTopic ( FStringView InName ) const noexcept
{
    return Algo::FindIf( State->Topics.begin(), State->Topics.end(),
                         [InName] ( const FEngineBusState::FTopicEntry &Entry ) noexcept -> Bool
    {
        return Entry.Name == InName;
    } )->Topic.Get();
}

void Lumen::Runtime::FEngineBus::InsertTopic ( FStringView InName, TUniquePtr<Internal::FBusTopic> InTopic ) noexcept
{
    State->Topics.emplace_back( FString( InName ), std::move( InTopic ) );
}

Lumen::Runtime::Internal::FBusRequest *Lumen::Runtime::FEngineBus::FindRequest ( FStringView InName ) noexcept
{
    return Algo::FindIf( State->Requests.begin(), State->Requests.end(),
                         [InName] ( const FEngineBusState::FRequestEntry &Entry ) noexcept -> Bool
    {
        return Entry.Name == InName;
    } )->Request.Get();
}

void Lumen::Runtime::FEngineBus::InsertRequest ( FStringView InName, TUniquePtr<Internal::FBusRequest> InRequest ) noexcept
{
    State->Requests.emplace_back( FString( InName ), std::move( InRequest ) );
}

void Lumen::Runtime::FEngineBus::ClearResponder ( FStringView InName, FStringView InOwner ) noexcept
{
    if ( Internal::FBusRequest *Entry = FindRequest( InName ) )
    {
        if ( Entry->Owner == InOwner )
        {
            Entry->bActive = false;
        }
    }
}

void Lumen::Runtime::FEngineBus::DebugCheckAdvertised ( FStringView InTopicName ) const noexcept
{
#if LUMEN_BUILD_DEBUG
    const Internal::FBusTopic *Topic = FindTopic( InTopicName );
    LUMEN_ASSERT( Topic );
    LUMEN_ASSERT( not Topic->Advertisers.empty() );
#else
    static_cast<void>( InTopicName );
#endif
}
