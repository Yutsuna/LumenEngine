/**
 * @file WorldService.hpp
 * @brief World contract as topics: owning handles, a creation request, tick-failure events.
 */

#pragma once

#include <Core/NonCopyable.hpp>
#include <Memory/SharedPtr.hpp>
#include <Templates/Expected.hpp>

#include <World/World.hpp>

#include <Errors/RuntimeError.hpp>

#include <Engine/EngineBus.hpp>

#include <RuntimeExport.hpp>

namespace Lumen
{

namespace Internal
{
    struct FWorldLease;
}

namespace Runtime
{
    class FEngineWorldModule;
    class FEngineRendererModule;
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
 * @brief Removes a world from ticking on reset while renderer leases may retain its snapshots.
 *        Post() is the actor channel itself, not a module channel: it stays a direct method.
 */
class RUNTIME_EXPORT FWorldHandle final : public FNonCopyable
{
public:

    FWorldHandle () noexcept = default;
    FWorldHandle ( FWorldHandle &&InOther ) noexcept;
    FWorldHandle &operator=( FWorldHandle &&InOther ) noexcept;
    ~FWorldHandle () noexcept;

public:

    void Reset () noexcept;

    [[nodiscard]] Bool IsValid () const noexcept;
    [[nodiscard]] FWorld *Get () const noexcept;
    [[nodiscard]] UInt64 GetLastCompletedFrame () const noexcept;
    [[nodiscard]] FWorldIngressJournal *GetJournal () const noexcept;
    [[nodiscard]] TExpected<void, EWorldPostError> Post ( ActorID InTarget, const FMessage &InMessage ) noexcept;

private:

    explicit FWorldHandle ( TSharedPtr<Internal::FWorldLease> InLease ) noexcept;
    [[nodiscard]] const TSharedPtr<Internal::FWorldLease> &GetLease () const noexcept;

private:

    TSharedPtr<Internal::FWorldLease> Lease;

    friend class Runtime::FEngineWorldModule;
    friend class Runtime::FEngineRendererModule;
};

/**
 * @struct FWorldTickFailed
 * @brief Event topic: world tick failures are published, not polled.
 */
struct FWorldTickFailed
{
    EWorldTickError Error;
};

namespace Topics
{

    /**
     * @namespace World
     * @brief World contract as topics.
     */
    namespace World
    {

        /** @brief Create world request topic. Domain failures stay inside TLaunchResult. */
        inline constexpr Runtime::TBusRequestTopic<FWorldDesc, Runtime::TRuntimeResult<FWorldHandle>> Create{
            .Name = "World.Create" };

        /** @brief World tick failure event topic. */
        inline constexpr Runtime::TBusTopic<FWorldTickFailed> TickFailed{ .Name = "World.TickFailed" };

    } // namespace World

} // namespace Topics

} // namespace Lumen
