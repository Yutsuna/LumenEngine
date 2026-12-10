/**
 * @file ActorProtocolTests.cpp
 * @brief Contracts for actor message schemas and the runtime schema registry/manifest.
 */

#include <Actor/ActorProtocol.hpp>
#include <Tests/UnitTest.hpp>

namespace Lumen
{

namespace
{

    struct FProbePayload final
    {
        LUMEN_ACTOR_MESSAGE( "Tests.Protocol.Probe", 1 )

        Int32 Value = 0;
    };

    struct FProbePayloadV2 final
    {
        LUMEN_ACTOR_MESSAGE( "Tests.Protocol.Probe", 2 )

        Int32 Value = 0;
        Int32 Extra = 0;
    };

    struct FOtherPayload final
    {
        LUMEN_ACTOR_MESSAGE( "Tests.Protocol.Other", 1 )

        Int32 Value = 0;
    };

    struct FProbeEvent final
    {
        LUMEN_ACTOR_EVENT( "Tests.Protocol.ProbeEvent" )

        Int32 Value = 0;
    };

    struct FListedActor final
    {
        using Messages = TMessageList<FProbePayload>;
        using Events   = TEventList<FProbeEvent>;
    };

    static_assert( FProbePayload::MessageSchema.Id == FHash::StringHash( "Tests.Protocol.Probe" ) );
    static_assert( FProbePayload::MessageSchema.Id != InvalidMessageId );
    static_assert( FProbePayload::MessageSchema.Id == FProbePayloadV2::MessageSchema.Id );
    static_assert( FProbePayload::MessageSchema.Id != FOtherPayload::MessageSchema.Id );
    static_assert( Concepts::CMessageListed<FListedActor, FProbePayload> );
    static_assert( not Concepts::CMessageListed<FListedActor, FOtherPayload> );
    static_assert( Concepts::CEventListed<FListedActor, FProbeEvent> );
    static_assert( not Concepts::CEventListed<FListedActor, FProbePayload> );
    static_assert( Concepts::CActorMessage<FProbePayload> );
    static_assert( Concepts::CActorEvent<FProbeEvent> );

} // namespace

LUMEN_TEST( FMessageSchema, IdentityIsStableHashOfName )
{
    LUMEN_CHECK_EQ( FProbePayload::MessageSchema.Name, FStringView( "Tests.Protocol.Probe" ) );
    LUMEN_CHECK_EQ( FProbePayload::MessageSchema.Version, 1ULL );
    LUMEN_CHECK_EQ( FProbePayloadV2::MessageSchema.Version, 2ULL );
}

LUMEN_TEST( FMessageSchemaRegistry, RejectsDuplicateNameAndHashCollision )
{
    FMessageSchemaRegistry Registry;
    Registry.Reserve( 4ULL );

    const FMessageSchemaRecord First{ .Name = "Tests.Registry.First", .Id = 111ULL, .Version = 1ULL, .PayloadSize = 4ULL };

    LUMEN_CHECK_HAS_VALUE( Registry.Register( First ) );
    LUMEN_CHECK_EQ( Registry.GetCount(), 1ULL );
    LUMEN_CHECK_EQ( Registry.GetCapacity(), 4ULL );

    const FMessageSchemaRecord DuplicateName{
        .Name = "Tests.Registry.First", .Id = 222ULL, .Version = 1ULL, .PayloadSize = 4ULL };
    const auto DuplicateResult = Registry.Register( DuplicateName );

    LUMEN_CHECK_HAS_ERROR( DuplicateResult );
    LUMEN_CHECK_EQ( DuplicateResult.Error(), EMessageSchemaError::DuplicateName );

    const FMessageSchemaRecord Collision{ .Name = "Tests.Registry.Second", .Id = 111ULL, .Version = 1ULL, .PayloadSize = 4ULL };
    const auto CollisionResult = Registry.Register( Collision );

    LUMEN_CHECK_HAS_ERROR( CollisionResult );
    LUMEN_CHECK_EQ( CollisionResult.Error(), EMessageSchemaError::HashCollision );

    const FMessageSchemaRecord InvalidId{
        .Name = "Tests.Registry.Third", .Id = InvalidMessageId, .Version = 1ULL, .PayloadSize = 4ULL };
    const auto InvalidResult = Registry.Register( InvalidId );

    LUMEN_CHECK_HAS_ERROR( InvalidResult );
    LUMEN_CHECK_EQ( InvalidResult.Error(), EMessageSchemaError::InvalidId );
    LUMEN_CHECK_EQ( Registry.GetCount(), 1ULL );
}

LUMEN_TEST( FMessageSchemaRegistry, RejectsBeyondReservedCapacity )
{
    FMessageSchemaRegistry Registry;
    Registry.Reserve( 1ULL );

    LUMEN_CHECK_HAS_VALUE( Registry.Register(
        FMessageSchemaRecord{ .Name = "Tests.Registry.Only", .Id = 777ULL, .Version = 1ULL, .PayloadSize = 4ULL } ) );

    const auto OverflowResult = Registry.Register(
        FMessageSchemaRecord{ .Name = "Tests.Registry.Overflow", .Id = 888ULL, .Version = 1ULL, .PayloadSize = 4ULL } );

    LUMEN_CHECK_HAS_ERROR( OverflowResult );
    LUMEN_CHECK_EQ( OverflowResult.Error(), EMessageSchemaError::CapacityExceeded );
}

LUMEN_TEST( FMessageSchemaRegistry, ValidatesManifestAgainstRegisteredSchemas )
{
    FMessageSchemaRegistry Registry;
    Registry.Reserve( 4ULL );

    LUMEN_CHECK_HAS_VALUE( Registry.Register( FMessageSchemaRecord::Of<FProbePayload>() ) );
    LUMEN_CHECK_HAS_VALUE( Registry.Register( FMessageSchemaRecord::Of<FOtherPayload>() ) );

    const FMessageSchemaRecord Expected[] = { FMessageSchemaRecord::Of<FProbePayload>(),
                                              FMessageSchemaRecord::Of<FOtherPayload>() };

    LUMEN_CHECK_HAS_VALUE( Registry.ValidateManifest( TSpan<const FMessageSchemaRecord>( Expected ) ) );

    FMessageSchemaRecord WrongVersion = FMessageSchemaRecord::Of<FProbePayload>();
    WrongVersion.Version              = 99ULL;

    const auto VersionResult = Registry.ValidateManifest( TSpan<const FMessageSchemaRecord>( &WrongVersion, 1ULL ) );

    LUMEN_CHECK_HAS_ERROR( VersionResult );
    LUMEN_CHECK_EQ( VersionResult.Error(), EMessageSchemaError::SchemaMismatch );

    FMessageSchemaRecord WrongSize = FMessageSchemaRecord::Of<FProbePayload>();
    WrongSize.PayloadSize          = sizeof( FProbePayload ) + 4ULL;

    const auto SizeResult = Registry.ValidateManifest( TSpan<const FMessageSchemaRecord>( &WrongSize, 1ULL ) );

    LUMEN_CHECK_HAS_ERROR( SizeResult );
    LUMEN_CHECK_EQ( SizeResult.Error(), EMessageSchemaError::SchemaMismatch );

    const FMessageSchemaRecord Unknown{ .Name = "Tests.Registry.Unknown", .Id = 424242ULL, .Version = 1ULL, .PayloadSize = 4ULL };

    const auto UnknownResult = Registry.ValidateManifest( TSpan<const FMessageSchemaRecord>( &Unknown, 1ULL ) );

    LUMEN_CHECK_HAS_ERROR( UnknownResult );
    LUMEN_CHECK_EQ( UnknownResult.Error(), EMessageSchemaError::SchemaMismatch );
}

LUMEN_TEST( FMessageSchemaRegistry, RegisteredNameOutlivesCallerBuffer )
{
    FMessageSchemaRegistry Registry;
    Registry.Reserve( 2ULL );

    /**
     * INFO: The record owns its name: registering from a temporary caller buffer and destroying that buffer
     *       must leave duplicate detection and manifest validation working on the stored copy.
     */
    {
        FString TemporaryName = "Tests.Registry.TemporaryLongName";

        const FMessageSchemaRecord Record{ .Name = TemporaryName, .Id = 31337ULL, .Version = 1ULL, .PayloadSize = 4ULL };

        LUMEN_CHECK_HAS_VALUE( Registry.Register( Record ) );
    }

    const FMessageSchemaRecord Expected{
        .Name = "Tests.Registry.TemporaryLongName", .Id = 31337ULL, .Version = 1ULL, .PayloadSize = 4ULL };

    LUMEN_CHECK_HAS_VALUE( Registry.ValidateManifest( TSpan<const FMessageSchemaRecord>( &Expected, 1ULL ) ) );

    const auto DuplicateResult = Registry.Register( Expected );

    LUMEN_CHECK_HAS_ERROR( DuplicateResult );
    LUMEN_CHECK_EQ( DuplicateResult.Error(), EMessageSchemaError::DuplicateName );
}

} // namespace Lumen
