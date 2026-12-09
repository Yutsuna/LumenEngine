/**
 * @file WorldService.hpp
 * @brief World service topics, lifecycle owners, shared leases and tick-failure events.
 */

#pragma once

#include <Core/NonCopyable.hpp>
#include <Engine/EngineBus.hpp>
#include <Errors/RuntimeError.hpp>
#include <Maths/Matrix.hpp>
#include <Memory/SharedPtr.hpp>
#include <RuntimeExport.hpp>
#include <Templates/Expected.hpp>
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

    void Reset () noexcept;
    [[nodiscard]] Bool IsValid () const noexcept;
    /** NOTE: Legacy control adapter retained until the Game SDK migration is complete. */
    [[nodiscard]] FWorld *Get () const noexcept;
    /** @brief Returns the last completed frame while storage is retained, including after closure. */
    [[nodiscard]] UInt64 GetLastCompletedFrame () const noexcept;
    /** NOTE: Legacy ingress adapter retained until the Game SDK migration is complete. */
    [[nodiscard]] FWorldIngressJournal *GetJournal () const noexcept;
    [[nodiscard]] TExpected<void, EWorldPostError> Post ( ActorID InTarget, const FMessage &InMessage ) noexcept;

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

    void Reset () noexcept;
    [[nodiscard]] Bool IsValid () const noexcept;
    /** NOTE: Legacy control adapter retained until the Game SDK migration is complete. */
    [[nodiscard]] FWorld *Get () const noexcept;
    /** @brief Returns the last completed frame while storage is retained, including after closure. */
    [[nodiscard]] UInt64 GetLastCompletedFrame () const noexcept;
    /** NOTE: Legacy ingress adapter retained until the Game SDK migration is complete. */
    [[nodiscard]] FWorldIngressJournal *GetJournal () const noexcept;
    [[nodiscard]] TExpected<void, EWorldPostError> Post ( ActorID InTarget, const FMessage &InMessage ) noexcept;
    [[nodiscard]] operator FWorldHandle () const noexcept;

    /**
     * @brief Forwards the world's spawn/register/initial-transform recipe on this owner.
     * @details A closed world fails with EActorSpawnError::WorldClosed without touching its storage.
     */
    template <typename ActorType, typename... Args>
    [[nodiscard]] TExpected<TSharedRef<ActorType>, EActorSpawnError>
    TrySpawnSpatialActor ( const Maths::FMat4x4f &InInitialTransform, Args &&...InArgs ) noexcept;

private:

    explicit FWorldOwner ( TSharedPtr<Runtime::Internal::FWorldLease> InLease ) noexcept;

private:

    TSharedPtr<Runtime::Internal::FWorldLease> Lease;
    friend class Runtime::FEngineWorldModule;
};

namespace Topics
{
    namespace World
    {
        inline constexpr Runtime::TBusRequestTopic<FWorldDesc, Runtime::TRuntimeResult<FWorldOwner>> Create{ .Name =
                                                                                                                 "World.Create" };
        inline constexpr Runtime::TBusEventTopic<EWorldTickError> TickFailed{ .Name = "World.TickFailed" };
    } // namespace World
} // namespace Topics

} // namespace Lumen

#include "Inline/WorldService.inl"
