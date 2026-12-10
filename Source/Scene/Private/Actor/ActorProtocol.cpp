/**
 * @file ActorProtocol.cpp
 * @brief Runtime message schema registry and once-only typed dispatch diagnostics.
 */

#include <Actor/ActorProtocol.hpp>
#include <Actor/ActorTypes.hpp>

#include <HAL/LockGuard.hpp>
#include <HAL/PlatformMutex.hpp>
#include <Logging/Logger.hpp>

/**
 * Private
 */

namespace
{

constexpr Lumen::USize MessageDiagnosticCapacity     = 128ULL;
constexpr Lumen::UInt32 UnknownMessageDiagnosticKind = 0U;
constexpr Lumen::UInt32 InvalidMessageDiagnosticKind = 1U;

/**
 * @struct FMessageDiagnosticKey
 * @brief A key used to identify a diagnostic entry for a message.
 */
struct FMessageDiagnosticKey final
{
    Lumen::USize ActorTypeId    = 0ULL;
    Lumen::FMessageId MessageId = Lumen::InvalidMessageId;
    Lumen::UInt32 Kind          = 0U;

    constexpr Lumen::Bool operator==( const FMessageDiagnosticKey & ) const noexcept = default;
};

/**
 * @struct FMessageDiagnostics
 * @brief Manages diagnostic entries for messages.
 */
struct FMessageDiagnostics final
{
    mutable Lumen::HAL::FPlatformMutex Mutex;
    Lumen::TVector<FMessageDiagnosticKey> SeenKeys;
    Lumen::UInt64 UnknownMessageLogCount = 0ULL;
    Lumen::UInt64 DroppedDiagnosticCount = 0ULL;
    Lumen::Bool bReserved                = false;
};

inline FMessageDiagnostics &GetDiagnostics () noexcept
{
    static FMessageDiagnostics Diagnostics;

    return Diagnostics;
}

/* */

/** @brief Claims the first occurrence of one diagnostic key; returns true when the caller must log. */
Lumen::Bool TryClaimDiagnostic ( const FMessageDiagnosticKey &InKey ) noexcept
{
    FMessageDiagnostics &Diagnostics = GetDiagnostics();

    const Lumen::HAL::TUniqueLock<Lumen::HAL::FPlatformMutex> Lock( Diagnostics.Mutex );

    /**
     * INFO: Reserve storage once while holding the mutex so later insertions up to
     * the fixed diagnostic capacity do not need to reallocate.
     */
    if ( not Diagnostics.bReserved )
    {
        Diagnostics.SeenKeys.reserve( MessageDiagnosticCapacity );
        Diagnostics.bReserved = true;
    }

    /**
     * INFO: Suppress a diagnostic if this key has already been claimed, ensuring
     * that each actor type, message ID, and diagnostic kind is logged only once.
     */
    for ( const FMessageDiagnosticKey &SeenKey : Diagnostics.SeenKeys )
    {
        if ( SeenKey == InKey )
        {
            return false;
        }
    }

    /**
     * INFO: Stop recording new keys once the fixed capacity is reached and count
     * each unique diagnostic that cannot be stored as dropped.
     */
    if ( Diagnostics.SeenKeys.size() >= MessageDiagnosticCapacity )
    {
        ++Diagnostics.DroppedDiagnosticCount;

        return false;
    }

    /**
     * INFO: Record the newly claimed key and increment the unknown-message log
     * count only for unknown-message diagnostics.
     */
    Diagnostics.SeenKeys.push_back( InKey );
    if ( InKey.Kind == UnknownMessageDiagnosticKind )
    {
        ++Diagnostics.UnknownMessageLogCount;
    }

    return true;
}

} // namespace

/**
 * Public
 */

void Lumen::FMessageSchemaRegistry::Reserve ( const USize InCapacity )
{
    if ( InCapacity > Capacity )
    {
        Records.reserve( InCapacity );
        Capacity = InCapacity;
    }
}

/* */

Lumen::TExpected<void, Lumen::EMessageSchemaError>
Lumen::FMessageSchemaRegistry::Register ( const FMessageSchemaRecord &InRecord ) noexcept
{
    if ( InRecord.Name.empty() or InRecord.Id == InvalidMessageId ) [[unlikely]]
    {
        return MakeUnexpected( EMessageSchemaError::InvalidId );
    }

    /**
     * INFO: Check for duplicate names or hash collisions before registering.
     */

    for ( const FMessageSchemaRecord &ExistingRecord : Records )
    {
        if ( ExistingRecord.Name == InRecord.Name )
        {
            return MakeUnexpected( EMessageSchemaError::DuplicateName );
        }
        if ( ExistingRecord.Id == InRecord.Id )
        {
            return MakeUnexpected( EMessageSchemaError::HashCollision );
        }
    }

    if ( Records.size() >= Capacity ) [[unlikely]]
    {
        return MakeUnexpected( EMessageSchemaError::CapacityExceeded );
    }
    Records.push_back( InRecord );

    return {};
}

/* */

Lumen::TExpected<void, Lumen::EMessageSchemaError>
Lumen::FMessageSchemaRegistry::ValidateManifest ( const TSpan<const FMessageSchemaRecord> InExpected ) const noexcept
{

    /**
     * INFO: Validate every expected schema record against the registry so the manifest
     * contains only valid records that exactly match registered schemas.
     */

    for ( const FMessageSchemaRecord &ExpectedRecord : InExpected )
    {
        /**
         * INFO: Reject records without a name or with the reserved invalid message ID.
         */

        if ( ExpectedRecord.Name.empty() or ExpectedRecord.Id == InvalidMessageId ) [[unlikely]]
        {
            return MakeUnexpected( EMessageSchemaError::InvalidId );
        }

        /**
         * INFO: Find the registered schema with the same name as this expected record.
         */

        const FMessageSchemaRecord *RegisteredRecord = nullptr;
        for ( const FMessageSchemaRecord &CandidateRecord : Records )
        {
            if ( CandidateRecord.Name == ExpectedRecord.Name )
            {
                RegisteredRecord = &CandidateRecord;
                break;
            }
        }

        /**
         * INFO: Require a matching registered record and reject missing or differing schemas.
         */

        if ( RegisteredRecord == nullptr or not( *RegisteredRecord == ExpectedRecord ) ) [[unlikely]]
        {
            return MakeUnexpected( EMessageSchemaError::SchemaMismatch );
        }
    }

    return {};
}

/* */

Lumen::USize Lumen::FMessageSchemaRegistry::GetCount () const noexcept
{
    return Records.size();
}

/* */

Lumen::USize Lumen::FMessageSchemaRegistry::GetCapacity () const noexcept
{
    return Capacity;
}

/* */

void Lumen::Internal::LogUnknownMessageOnce ( const USize InActorTypeId, const FMessageId InMessageId ) noexcept
{
    const FMessageDiagnosticKey Key = {
        .ActorTypeId = InActorTypeId,
        .MessageId   = InMessageId,
        .Kind        = UnknownMessageDiagnosticKind,
    };
    if ( TryClaimDiagnostic( Key ) )
    {
        LUMEN_LOG_WARNING( LogActor, "Typed actor (type {}): unknown message id {} ignored.", InActorTypeId, InMessageId );
    }
}

/* */

void Lumen::Internal::LogInvalidMessageOnce ( const USize InActorTypeId, const FMessageId InMessageId ) noexcept
{
    const FMessageDiagnosticKey Key = {
        .ActorTypeId = InActorTypeId,
        .MessageId   = InMessageId,
        .Kind        = InvalidMessageDiagnosticKind,
    };
    if ( TryClaimDiagnostic( Key ) )
    {
        LUMEN_LOG_WARNING( LogActor, "Typed actor (type {}): message id {} rejected (payload size or validity).", InActorTypeId,
                           InMessageId );
    }
}

/* */

Lumen::UInt64 Lumen::Internal::GetUnknownMessageLogCount () noexcept
{
    FMessageDiagnostics &Diagnostics = GetDiagnostics();

    const HAL::TUniqueLock<HAL::FPlatformMutex> Lock( Diagnostics.Mutex );

    return Diagnostics.UnknownMessageLogCount;
}

/* */

Lumen::UInt64 Lumen::Internal::GetDroppedMessageDiagnosticCount () noexcept
{
    FMessageDiagnostics &Diagnostics = GetDiagnostics();

    const HAL::TUniqueLock<HAL::FPlatformMutex> Lock( Diagnostics.Mutex );

    return Diagnostics.DroppedDiagnosticCount;
}
