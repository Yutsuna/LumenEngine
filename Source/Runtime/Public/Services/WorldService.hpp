/**
 * @file WorldService.hpp
 * @brief World service topics, owning handles and tick-failure events.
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
    CapacityExceeded,
    FrameOrderViolation,
};

/**
 * @class FWorldHandle
 * @brief Removes a world from ticking on reset while render sessions may retain its snapshots.
 */
class RUNTIME_EXPORT FWorldHandle final : public FNonCopyable
{
public:

    FWorldHandle () noexcept = default;
    FWorldHandle ( FWorldHandle &&InOther ) noexcept;
    FWorldHandle &operator=( FWorldHandle &&InOther ) noexcept;
    ~FWorldHandle () noexcept;

    void Reset () noexcept;
    [[nodiscard]] Bool IsValid () const noexcept;
    [[nodiscard]] FWorld *Get () const noexcept;
    [[nodiscard]] UInt64 GetLastCompletedFrame () const noexcept;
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
    friend class Runtime::FEngineWorldModule;
    friend class Runtime::FEngineRendererModule;
    friend class Runtime::FEngineOrbitModule;
};

namespace Topics
{
    namespace World
    {
        inline constexpr Runtime::TBusRequestTopic<FWorldDesc, Runtime::TRuntimeResult<FWorldHandle>> Create{
            .Name = "World.Create" };
        inline constexpr Runtime::TBusEventTopic<EWorldTickError> TickFailed{ .Name = "World.TickFailed" };
    } // namespace World
} // namespace Topics

} // namespace Lumen

#include "Inline/WorldService.inl"
