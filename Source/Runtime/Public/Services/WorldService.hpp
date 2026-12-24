/**
 * @file WorldService.hpp
 * @brief World service topics, lifecycle owners, shared leases and tick-failure events.
 */

#pragma once

#include <Core/NonCopyable.hpp>
#include <Maths/Matrix.hpp>
#include <Memory/SharedPtr.hpp>
#include <Script/ScriptMarshal.hpp>
#include <String/String.hpp>
#include <Templates/Expected.hpp>

#include <RuntimeExport.hpp>

#include <Engine/EngineBus.hpp>
#include <Errors/RuntimeError.hpp>
#include <Services/RendererAssetHandles.hpp>
#include <Services/ServiceOwner.hpp>
#include <World/World.hpp>

namespace Lumen
{

namespace Runtime
{

    class FEngineWorldModule;
    class FEngineRendererModule;
    class FEngineOrbitModule;
    class FEngineEnvironmentModule;

    namespace Internal
    {

        struct FWorldLease;
        class FWorldServiceTestAccess;
        struct FActorType;

    } // namespace Internal

} // namespace Runtime

/**
 * @enum EWorldPostError
 * @brief Failures accepted while journaling an external world message.
 */
enum class EWorldPostError : UInt8
{
    InvalidHandle,
    WorldClosed,
    CapacityExceeded,
    FrameOrderViolation,
};

/** @brief Converts a world post failure into an interactive script error (ADL hook for LUMEN_TRY). */
[[nodiscard]] Script::FScriptError ConvertError ( Internal::TErrorTag<Script::FScriptError> LUMEN_UNUSED InTag,
                                                  EWorldPostError InError ) noexcept;

/**
 * @class FWorldHandle
 * @brief Copyable lease retaining world storage after its logical closure.
 * @details Releasing a lease never closes the world or joins its workers. Changing the world takes an
 *          FWorldControl; the last completed frame remains readable after logical closure.
 */
class RUNTIME_EXPORT FWorldHandle final
{
public:

    FWorldHandle () noexcept                                        = default;
    FWorldHandle ( const FWorldHandle &InOther ) noexcept           = default;
    FWorldHandle ( FWorldHandle &&InOther ) noexcept                = default;
    FWorldHandle &operator=( const FWorldHandle &InOther ) noexcept = default;
    FWorldHandle &operator=( FWorldHandle &&InOther ) noexcept      = default;
    ~FWorldHandle () noexcept                                       = default;

public:

    /** @brief Resets the handle, releasing any associated lease. */
    void Reset () noexcept;

    /** @brief Returns whether the handle is valid. */
    [[nodiscard]] Bool IsValid () const noexcept;

    /** @brief Returns the last completed frame while storage is retained, including after closure. */
    [[nodiscard]] UInt64 GetLastCompletedFrame () const noexcept;

    /** @brief Returns the stable world identity while this lease is active, or zero otherwise. */
    [[nodiscard]] UInt64 GetWorldId () const noexcept;

    /** @brief Posts a message to the world ingress journal. */
    [[nodiscard]] TExpected<void, EWorldPostError> Post ( FActorId InTarget, const FMessage &InMessage ) const noexcept;

private:

    explicit FWorldHandle ( TSharedPtr<Runtime::Internal::FWorldLease> InLease ) noexcept;
    [[nodiscard]] const TSharedPtr<Runtime::Internal::FWorldLease> &GetLease () const noexcept;

private:

    TSharedPtr<Runtime::Internal::FWorldLease> Lease;
    friend class FWorldControl;
    friend class FWorldOwner;
    friend class Runtime::FEngineWorldModule;
    friend class Runtime::FEngineRendererModule;
    friend class Runtime::FEngineOrbitModule;
    friend class Runtime::FEngineEnvironmentModule;
    friend class Runtime::Internal::FWorldServiceTestAccess;
};

/**
 * @class TActorRef
 * @brief Typed, weak, generation-checked address of one actor, posting through the world ingress journal.
 */
template <typename TActorType> class TActorRef final
{
public:

    TActorRef () noexcept = default;
    TActorRef ( FWorldHandle InWorld, const FActorId InId ) noexcept;

public:

    /** @brief Journals one listed message for the next tick; compile error if the message is not in TActorType::Messages. */
    template <Concepts::CActorMessage TMessage>
        requires Concepts::CMessageListed<TActorType, TMessage>
    [[nodiscard]] TExpected<void, EWorldPostError> Post ( const TMessage &InMessage ) const noexcept;

    /** @brief Fire-and-forget Post: a transport rejection is logged terminally by the engine. */
    template <Concepts::CActorMessage TMessage>
        requires Concepts::CMessageListed<TActorType, TMessage>
    void Tell ( const TMessage &InMessage ) const noexcept;

    /** @return True when the world lease is live and the id is non-zero (transport validity only). */
    [[nodiscard]] Bool IsValid () const noexcept;

    /** @return The generational actor id this reference addresses. */
    [[nodiscard]] FActorId GetId () const noexcept;

    /** @return The stable world identity this reference addresses (0 when the transport is invalid). */
    [[nodiscard]] UInt64 GetWorldId () const noexcept;

    /** @return The world lease this reference posts through. */
    [[nodiscard]] const FWorldHandle &GetWorld () const noexcept;

    explicit operator Bool () const noexcept;

private:

    FWorldHandle World;
    FActorId Id = InvalidActorId;
};

/**
 * @class FWorldControl
 * @brief Copyable right to change a world without owning it: the owner closes the world, not a control.
 * @details Every operation is control-thread only, outside actor phases. A control obtained with World.Find
 *          belongs to a guest: what it spawned is destroyed when World.UnregisterOwner names that guest.
 */
class RUNTIME_EXPORT FWorldControl final
{
public:

    FWorldControl () noexcept = default;

public:

    [[nodiscard]] Bool IsValid () const noexcept;
    /** @brief Returns the stable world identity while the world is open, or zero otherwise. */
    [[nodiscard]] UInt64 GetWorldId () const noexcept;
    [[nodiscard]] operator FWorldHandle () const noexcept;

    /**
     * @brief Descriptive typed spawn: applies the transform, attaches the mesh and returns a weak typed reference.
     * @details Validation (closed world, descriptor shape, transform finiteness, handle liveness, mesh
     *          capacity) runs before any mutation. If attaching fails after the spawn recipe, the actor is
     *          destroyed again; that rollback can itself be refused (partition journal pressure), in which
     *          case the refusal is logged terminally and the destroy is queued on the lease for the
     *          tick-end purge.
     */
    template <typename TActorType, typename... Args>
    [[nodiscard]] TExpected<TActorRef<TActorType>, EActorSpawnError> Spawn ( const FSpawnDesc &InDesc = {},
                                                                             Args &&...InArgs ) const noexcept;

    /** @brief Destroys an actor; the mesh it retained is released at the end of the tick. */
    [[nodiscard]] TExpected<void, EActorDestroyError> DestroyActor ( FActorId InActorId ) const noexcept;

    /**
     * @brief Attaches authored mesh content to an existing actor, replacing any previous attachment.
     * @details Handle liveness is validated here, before the world's POD record is written; the world
     *          retains the handles until detach, actor destruction or world closure.
     */
    [[nodiscard]] TExpected<void, EWorldRenderContentError> AttachMesh ( FActorId InActorId,
                                                                         const FMeshAttachment &InMesh ) const noexcept;

    /**
     * @brief Detaches the authored mesh of an actor, if any.
     * @details Idempotent for an existing actor without a mesh. When the actor is already gone the
     *          retained handles are still released and UnknownActor is returned.
     */
    [[nodiscard]] TExpected<void, EWorldRenderContentError> DetachMesh ( FActorId InActorId ) const noexcept;

private:

    explicit FWorldControl ( TSharedPtr<Runtime::Internal::FWorldLease> InLease, FString InGuest = {} ) noexcept;

    /** @return Null once the world is closed. */
    [[nodiscard]] FWorld *GetOpenWorld () const noexcept;
    void RecordSpawn ( FActorId InActorId ) const noexcept;
    void RecordPendingDestroy ( FActorId InActorId ) const noexcept;

private:

    TSharedPtr<Runtime::Internal::FWorldLease> Lease;
    FString Guest; /**< Module the spawned actors belong to; empty when they belong to the world. */

    friend class FWorldOwner;
    friend class Runtime::FEngineWorldModule;
    friend struct FScriptWorld;
};

/**
 * @class FWorldOwner
 * @brief Move-only owner requesting logical world closure while copied leases retain its storage.
 */
class RUNTIME_EXPORT FWorldOwner final : public FNonCopyable
{
public:

    FWorldOwner () noexcept = default;
    FWorldOwner ( FWorldOwner &&InOther ) noexcept;
    FWorldOwner &operator=( FWorldOwner &&InOther ) noexcept;
    ~FWorldOwner () noexcept;

public:

    void Reset () noexcept;
    [[nodiscard]] Bool IsValid () const noexcept;
    /** @brief Returns the last completed frame while storage is retained, including after closure. */
    [[nodiscard]] UInt64 GetLastCompletedFrame () const noexcept;
    /** @brief Returns the stable world identity while this owner is active, or zero otherwise. */
    [[nodiscard]] UInt64 GetWorldId () const noexcept;
    [[nodiscard]] TExpected<void, EWorldPostError> Post ( FActorId InTarget, const FMessage &InMessage ) const noexcept;
    [[nodiscard]] operator FWorldHandle () const noexcept;
    [[nodiscard]] operator FWorldControl () const noexcept;

    /** @brief FWorldControl::Spawn. */
    template <typename TActorType, typename... Args>
    [[nodiscard]] TExpected<TActorRef<TActorType>, EActorSpawnError> Spawn ( const FSpawnDesc &InDesc = {},
                                                                             Args &&...InArgs ) noexcept;

    /** @brief FWorldControl::DestroyActor. */
    [[nodiscard]] TExpected<void, EActorDestroyError> DestroyActor ( FActorId InActorId ) noexcept;

    /** @brief FWorldControl::AttachMesh. */
    [[nodiscard]] TExpected<void, EWorldRenderContentError> AttachMesh ( FActorId InActorId,
                                                                         const FMeshAttachment &InMesh ) noexcept;

    /** @brief FWorldControl::DetachMesh. */
    [[nodiscard]] TExpected<void, EWorldRenderContentError> DetachMesh ( FActorId InActorId ) noexcept;

private:

    explicit FWorldOwner ( TSharedPtr<Runtime::Internal::FWorldLease> InLease ) noexcept;

private:

    TSharedPtr<Runtime::Internal::FWorldLease> Lease;
    friend class Runtime::FEngineWorldModule;
    friend class Runtime::Internal::FWorldServiceTestAccess;
};

/**
 * @struct FActorMessageBinding
 * @brief One message an actor type lists, postable by name.
 */
struct FActorMessageBinding final
{
    FStringView Name; /**< Schema name. */

    /** @brief Null when the payload is native-only. */
    Script::TScriptResult<void> ( *Post )( const FWorldHandle &InWorld,
                                           FActorId InTarget,
                                           const Script::FValue &InPayload,
                                           Script::FCallArena &InArena ) noexcept = nullptr;
};

/** @brief The bindings of TActorType::Messages, in static storage. */
template <typename TActorType> [[nodiscard]] TSpan<const FActorMessageBinding> GetActorMessageBindings () noexcept;

/**
 * @struct FScriptActor
 * @brief An actor seen from a script: a TActorRef whose type is only known at run time.
 */
struct RUNTIME_EXPORT FScriptActor final
{
    FWorldHandle World;
    FActorId Id           = InvalidActorId;
    UInt64 ActorTypeToken = 0ULL;
    TSpan<const FActorMessageBinding> Messages{};

    /** @brief Journals a listed message by schema name (any case); fields left out keep their defaults. */
    [[nodiscard]] Script::TScriptResult<void> Post ( const FString &InMessage, const Script::FValue &InPayload ) const noexcept;

    [[nodiscard]] Bool IsValid () const noexcept;
    [[nodiscard]] UInt64 GetId () const noexcept;
    [[nodiscard]] UInt64 GetWorldId () const noexcept;
};

/**
 * @struct FScriptWorld
 * @brief A world seen from a script: owned (World.Create), controlled (World.Find) or only
 *        identified, when it was received as a handle.
 */
struct RUNTIME_EXPORT FScriptWorld final
{
    TSharedPtr<FWorldOwner> Owner{}; /**< Empty unless the script owns the world. */
    FWorldControl Control{};         /**< Invalid for a handle-only value. */
    FWorldHandle Handle{};

    /**
     * @brief Spawns a registered actor type. InOptions is null or an FSpawnDesc ("Transform", "Mesh")
     *        with an optional "Arguments" member for the type's own arguments.
     */
    [[nodiscard]] Script::TScriptResult<Script::FValue> Spawn ( const FString &InType, const Script::FValue &InOptions ) noexcept;

    [[nodiscard]] Script::TScriptResult<void> DestroyActor ( const FScriptActor &InActor ) noexcept;
    [[nodiscard]] Script::TScriptResult<void> AttachMesh ( const FScriptActor &InActor, const FMeshAttachment &InMesh ) noexcept;
    [[nodiscard]] Script::TScriptResult<void> DetachMesh ( const FScriptActor &InActor ) noexcept;

    [[nodiscard]] Bool IsValid () const noexcept;
    [[nodiscard]] UInt64 GetWorldId () const noexcept;

    /** @brief Closes the world now, for every value sharing its ownership; refused to a script that does not own it. */
    [[nodiscard]] Script::TScriptResult<void> Close () noexcept;

private:

    [[nodiscard]] Script::TScriptResult<void> CheckControl () const noexcept;
    [[nodiscard]] Script::TScriptResult<void> CheckControl ( const FScriptActor &InActor ) const noexcept;
};

/**
 * @struct FActorTypeRegistration
 * @brief World.RegisterActorType payload; use FActorTypeRegistrar rather than filling it.
 */
struct FActorTypeRegistration final
{
    FStringView Name;
    const Runtime::Internal::FActorType *Type = nullptr; /**< Static storage. */
};

/**
 * @struct FWorldShare
 * @brief World.Share payload: the name other modules find a world by.
 */
struct FWorldShare final
{
    FString Name;
    FWorldControl World;
};

/**
 * @struct FWorldQuery
 * @brief World.Find payload.
 */
struct FWorldQuery final
{
    FString Name; /**< Any case. */
};

/**
 * @struct FWorldStatisticsQuery
 * @brief Payload of World.GetStatistics.
 */
struct FWorldStatisticsQuery final
{
    /* */
};

/**
 * @struct FWorldStatistics
 * @brief What the open worlds contain, added up.
 */
struct FWorldStatistics final
{
    USize WorldCount  = 0ULL;
    USize ActorCount  = 0ULL; /**< Every actor. */
    USize EntityCount = 0ULL; /**< Actors with a position. */
    USize MeshCount   = 0ULL; /**< Meshes attached to an actor. */
};

namespace Script
{

    /** @brief The "Actor" script object. */
    template <> struct TObjectTraits<Lumen::FScriptActor>
    {
        static constexpr FStringView Name = "Actor";

        static constexpr TArray<FMethod, 4ULL> Methods{
            MakeMethod<Lumen::FScriptActor, &Lumen::FScriptActor::Post>( "Post" ),
            MakeMethod<Lumen::FScriptActor, &Lumen::FScriptActor::IsValid>( "IsValid" ),
            MakeMethod<Lumen::FScriptActor, &Lumen::FScriptActor::GetId>( "GetId" ),
            MakeMethod<Lumen::FScriptActor, &Lumen::FScriptActor::GetWorldId>( "GetWorldId" ),
        };
    };

    /* */

    /** @brief The "World" script object. */
    template <> struct TObjectTraits<Lumen::FScriptWorld>
    {
        static constexpr FStringView Name = "World";

        static constexpr TArray<FMethod, 7ULL> Methods{
            MakeMethod<Lumen::FScriptWorld, &Lumen::FScriptWorld::Spawn>( "Spawn" ),
            MakeMethod<Lumen::FScriptWorld, &Lumen::FScriptWorld::DestroyActor>( "DestroyActor" ),
            MakeMethod<Lumen::FScriptWorld, &Lumen::FScriptWorld::AttachMesh>( "AttachMesh" ),
            MakeMethod<Lumen::FScriptWorld, &Lumen::FScriptWorld::DetachMesh>( "DetachMesh" ),
            MakeMethod<Lumen::FScriptWorld, &Lumen::FScriptWorld::IsValid>( "IsValid" ),
            MakeMethod<Lumen::FScriptWorld, &Lumen::FScriptWorld::GetWorldId>( "GetWorldId" ),
            MakeMethod<Lumen::FScriptWorld, &Lumen::FScriptWorld::Close>( "Close" ),
        };
    };

} // namespace Script

namespace Parser
{

    /** @brief A handle is read from any World value. */
    template <> struct TParserBinding<Lumen::FWorldHandle>
    {
        [[nodiscard]] static FParserValue Serialize ( const Lumen::FWorldHandle &InValue );

        [[nodiscard]] static TParseResult<void> Deserialize ( const FParserValue &InNode,
                                                              Lumen::FWorldHandle &OutValue,
                                                              FStringView InPath,
                                                              const FDeserializeOptions &InOptions );
    };

    /** @brief A control is read from a World value that is owned or was found, never from a handle. */
    template <> struct TParserBinding<Lumen::FWorldControl>
    {
        [[nodiscard]] static FParserValue Serialize ( const Lumen::FWorldControl &InValue );

        [[nodiscard]] static TParseResult<void> Deserialize ( const FParserValue &InNode,
                                                              Lumen::FWorldControl &OutValue,
                                                              FStringView InPath,
                                                              const FDeserializeOptions &InOptions );
    };

    /** @brief An owner crosses one way: given away (Take) it becomes a controlling World value. */
    template <> struct TParserBinding<Lumen::FWorldOwner>
    {
        [[nodiscard]] static FParserValue Serialize ( const Lumen::FWorldOwner &InValue );
        [[nodiscard]] static FParserValue Take ( Lumen::FWorldOwner &&InValue );

        [[nodiscard]] static TParseResult<void> Deserialize ( const FParserValue &InNode,
                                                              Lumen::FWorldOwner &OutValue,
                                                              FStringView InPath,
                                                              const FDeserializeOptions &InOptions );
    };

    /** @brief A typed actor reference is an Actor value of the same type. */
    template <typename TActorType> struct TParserBinding<Lumen::TActorRef<TActorType>>
    {
        [[nodiscard]] static FParserValue Serialize ( const Lumen::TActorRef<TActorType> &InValue );

        [[nodiscard]] static TParseResult<void> Deserialize ( const FParserValue &InNode,
                                                              Lumen::TActorRef<TActorType> &OutValue,
                                                              FStringView InPath,
                                                              const FDeserializeOptions &InOptions );
    };

} // namespace Parser

namespace Topics
{

    namespace World
    {

        /** @brief World.Create */
        inline constexpr Runtime::TBusRequestTopic<FWorldDesc, Runtime::TRuntimeResult<FWorldOwner>> Create{
            .Name = "World.Create",
        };
        /** @brief World.Share: lets other modules find a world by name; released through World.UnregisterOwner. */
        inline constexpr Runtime::TBusRequestTopic<FWorldShare, Runtime::TRuntimeResult<void>> Share{ .Name = "World.Share" };
        /** @brief World.Find: a shared world, controlled as a guest of the calling module. */
        inline constexpr Runtime::TBusRequestTopic<FWorldQuery, Runtime::TRuntimeResult<FWorldControl>> Find{
            .Name = "World.Find",
        };
        /** @brief World.GetStatistics: totals over the open worlds. */
        inline constexpr Runtime::TBusRequestTopic<FWorldStatisticsQuery, FWorldStatistics> GetStatistics{
            .Name = "World.GetStatistics",
        };
        /** @brief World.RegisterActorType; released through World.UnregisterOwner. */
        inline constexpr Runtime::TBusRequestTopic<FActorTypeRegistration, Runtime::TRuntimeResult<void>> RegisterActorType{
            .Name = "World.RegisterActorType",
        };
        /** @brief World.UnregisterOwner: takes back the actor types, the shared names and the guest actors of a module. */
        inline constexpr Runtime::TBusCommandTopic<FServiceOwnerRelease> UnregisterOwner{ .Name = "World.UnregisterOwner" };
        /** @brief World.TickFailed */
        inline constexpr Runtime::TBusEventTopic<EWorldTickError> TickFailed{ .Name = "World.TickFailed" };

    } // namespace World

} // namespace Topics

} // namespace Lumen

#include "Inline/WorldService.inl"
