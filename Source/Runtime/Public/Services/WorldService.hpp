/**
 * @file WorldService.hpp
 * @brief World service topics, lifecycle owners, shared leases and tick-failure events.
 */

#pragma once

#include <Core/NonCopyable.hpp>
#include <Maths/Matrix.hpp>
#include <Memory/SharedPtr.hpp>
#include <Templates/Expected.hpp>

#include <RuntimeExport.hpp>

#include <Engine/EngineBus.hpp>
#include <Errors/RuntimeError.hpp>
#include <Services/RendererAssetHandles.hpp>
#include <World/World.hpp>

namespace Lumen
{

namespace Runtime
{

    class FEngineWorldModule;
    class FEngineRendererModule;
    class FEngineOrbitModule;

    namespace Internal
    {
        struct FWorldLease;
    }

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

/**
 * @class FWorldHandle
 * @brief Copyable lease retaining world storage after its logical closure.
 * @details Releasing a lease never closes the world or joins its workers. Control operations require an active
 *          FWorldOwner/provider pair; the last completed frame remains readable after logical closure.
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

    /** NOTE: Legacy control adapter retained until the Game SDK migration is complete. */
    [[nodiscard]] FWorld *Get () const noexcept;

    /** @brief Returns the last completed frame while storage is retained, including after closure. */
    [[nodiscard]] UInt64 GetLastCompletedFrame () const noexcept;

    /** NOTE: Legacy ingress adapter retained until the Game SDK migration is complete. */
    [[nodiscard]] FWorldIngressJournal *GetJournal () const noexcept;

    /** @brief Posts a message to the world ingress journal. */
    [[nodiscard]] TExpected<void, EWorldPostError> Post ( ActorID InTarget, const FMessage &InMessage ) const noexcept;

    /**
     * @brief Forwards the world's spawn/register/initial-transform recipe on this handle.
     * @details An invalid handle fails with EActorSpawnError::WorldClosed without touching any world.
     */
    template <typename ActorType, typename... Args>
    [[nodiscard]] TExpected<TSharedRef<ActorType>, EActorSpawnError>
    TrySpawnSpatialActor ( const Maths::FMat4x4f &InInitialTransform, Args &&...InArgs ) noexcept;

private:

    explicit FWorldHandle ( TSharedPtr<Runtime::Internal::FWorldLease> InLease ) noexcept;
    [[nodiscard]] const TSharedPtr<Runtime::Internal::FWorldLease> &GetLease () const noexcept;

private:

    TSharedPtr<Runtime::Internal::FWorldLease> Lease;
    friend class FWorldOwner;
    friend class Runtime::FEngineWorldModule;
    friend class Runtime::FEngineRendererModule;
    friend class Runtime::FEngineOrbitModule;
};

/**
 * @class TActorRef
 * @brief Typed, weak, generation-checked address of one actor, posting through the world ingress journal.
 */
template <typename TActorType> class TActorRef final
{
public:

    TActorRef () noexcept = default;
    TActorRef ( FWorldHandle InWorld, const ActorID InId ) noexcept;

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
    [[nodiscard]] ActorID GetId () const noexcept;

    /** @return The stable world identity this reference addresses (0 when the transport is invalid). */
    [[nodiscard]] UInt64 GetWorldId () const noexcept;

    explicit operator Bool () const noexcept;

private:

    FWorldHandle World;
    ActorID Id = InvalidActorID;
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
    /** NOTE: Legacy control adapter retained until the Game SDK migration is complete. */
    [[nodiscard]] FWorld *Get () const noexcept;
    /** @brief Returns the last completed frame while storage is retained, including after closure. */
    [[nodiscard]] UInt64 GetLastCompletedFrame () const noexcept;
    /** NOTE: Legacy ingress adapter retained until the Game SDK migration is complete. */
    [[nodiscard]] FWorldIngressJournal *GetJournal () const noexcept;
    [[nodiscard]] TExpected<void, EWorldPostError> Post ( ActorID InTarget, const FMessage &InMessage ) const noexcept;
    [[nodiscard]] operator FWorldHandle () const noexcept;

    /**
     * @brief Descriptive typed spawn: applies the transform, attaches the mesh and returns a weak typed reference.
     * @details Control-thread only, outside actor phases. Validation (closed world, descriptor shape,
     *          transform finiteness, handle liveness, mesh capacity) runs before any mutation. If attaching
     *          fails after the spawn recipe, the actor is destroyed again; that rollback can itself be
     *          refused (partition journal pressure), in which case the refusal is logged terminally and the
     *          destroy is queued on the lease for the tick-end purge.
     */
    template <typename TActorType, typename... Args>
    [[nodiscard]] TExpected<TActorRef<TActorType>, EActorSpawnError> Spawn ( const FSpawnDesc &InDesc = {},
                                                                             Args &&...InArgs ) noexcept;

    /**
     * @brief Attaches authored mesh content to an existing actor, replacing any previous attachment.
     * @details Control-thread only, outside actor phases. Handle liveness is validated here, before the
     *          world's POD record is written; the world retains the handles until detach, actor destruction
     *          or world closure.
     */
    [[nodiscard]] TExpected<void, EWorldRenderContentError> AttachMesh ( ActorID InActorId,
                                                                         const FMeshAttachment &InMesh ) noexcept;

    /**
     * @brief Detaches the authored mesh of an actor, if any.
     * @details Control-thread only, outside actor phases. Idempotent for an existing actor without a mesh.
     *          When the actor is already gone the retained handles are still released and UnknownActor is
     *          returned.
     */
    [[nodiscard]] TExpected<void, EWorldRenderContentError> DetachMesh ( ActorID InActorId ) noexcept;

    /**
     * @brief Forwards the world's spawn/register/initial-transform recipe on this owner.
     * @details A closed world fails with EActorSpawnError::WorldClosed without touching its storage.
     */
    template <typename ActorType, typename... Args>
    [[nodiscard]] TExpected<TSharedRef<ActorType>, EActorSpawnError>
    TrySpawnSpatialActor ( const Maths::FMat4x4f &InInitialTransform, Args &&...InArgs ) noexcept;

private:

    explicit FWorldOwner ( TSharedPtr<Runtime::Internal::FWorldLease> InLease ) noexcept;

    [[nodiscard]] TExpected<void, EWorldRenderContentError> AttachMeshInternal (
        const TSharedPtr<Runtime::Internal::FWorldLease> &InLease, ActorID InActorId, const FMeshAttachment &InMesh ) noexcept;

    void RecordPendingDestroyInternal ( const TSharedPtr<Runtime::Internal::FWorldLease> &InLease, ActorID InActorId ) noexcept;

private:

    TSharedPtr<Runtime::Internal::FWorldLease> Lease;
    friend class Runtime::FEngineWorldModule;
};

namespace Topics
{

    namespace World
    {

        /** @brief World.Create */
        inline constexpr Runtime::TBusRequestTopic<FWorldDesc, Runtime::TRuntimeResult<FWorldOwner>> Create{
            .Name = "World.Create",
        };
        /** @brief World.TickFailed */
        inline constexpr Runtime::TBusEventTopic<EWorldTickError> TickFailed{ .Name = "World.TickFailed" };

    } // namespace World

} // namespace Topics

} // namespace Lumen

#include "Inline/WorldService.inl"
