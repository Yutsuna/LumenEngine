
/**
 * @file EnvironmentService.hpp
 * @brief Engine environment service: one instanced sky/sun/clock per world, driven over the bus.
 */

#pragma once

#include <Engine/EngineBus.hpp>
#include <Errors/RuntimeError.hpp>
#include <RuntimeExport.hpp>
#include <Services/ScriptRef.hpp>
#include <Services/WorldService.hpp>

#include <HAL/PlatformTime.hpp>
#include <Memory/SharedPtr.hpp>
#include <String/String.hpp>

#include <Renderer/Execution/RenderFrameTypes.hpp>

namespace Lumen
{

namespace Runtime
{

    class FEngineEnvironmentModule;

    namespace Internal
    {

        struct FEnvironmentLeaseState;

    } // namespace Internal

} // namespace Runtime

/** @brief Upper bound (hours per second) of a held environment drive time rate; the provider clamps to it. */
inline constexpr Float32 MaxEnvironmentDriveTimeRateHoursPerSecond = 100.0F;

/** @brief Upper bound (coverage per second) of a held environment drive cloud rate; the provider clamps to it. */
inline constexpr Float32 MaxEnvironmentDriveCloudRatePerSecond = 2.0F;

/**
 * @brief Metres after which the provider wraps the integrated cloud wind offset.
 * @details A whole multiple of the path tracing cloud layer tile period: wrapping by any other
 *          amount would shift the noise pattern in one frame. Kept CPU-side so the integrated
 *          offset stays small and Float32 precision survives arbitrarily long sessions.
 */
inline constexpr Float32 EnvironmentCloudWindWrapMetres = 4000.0F;

/**
 * @struct FEnvironmentId
 * @brief Strong identity of one environment instance, allocated monotonically by the provider.
 * @details Never reused within a run, so a stale identifier can never alias a later instance.
 */
struct FEnvironmentId final
{
    constexpr FEnvironmentId () noexcept = default;
    constexpr explicit FEnvironmentId ( const UInt64 InValue ) noexcept;

    [[nodiscard]] constexpr Bool IsValid () const noexcept;
    [[nodiscard]] constexpr UInt64 GetValue () const noexcept;

    constexpr Bool operator==( const FEnvironmentId & ) const noexcept  = default;
    constexpr auto operator<=>( const FEnvironmentId & ) const noexcept = default;

private:

    UInt64 Value = 0ULL;
};

/** @brief The empty environment identity carried by default-constructed handles and refs. */
inline constexpr FEnvironmentId InvalidEnvironmentId{};

/**
 * @class FEnvironmentHandle
 * @brief Copyable lease on one environment instance; a lease only, operations stay bus topics.
 * @details Copying retains the instance; the last release marks it released and the provider
 *          retires it (publishing the default daylight state for its world) on its next drain
 *          point. Drive and Reset go through weak refs, never through the handle.
 */
class RUNTIME_EXPORT FEnvironmentHandle final
{
public:

    FEnvironmentHandle () noexcept = default;
    FEnvironmentHandle ( const FEnvironmentHandle &InOther ) noexcept;
    FEnvironmentHandle ( FEnvironmentHandle &&InOther ) noexcept;
    FEnvironmentHandle &operator=( const FEnvironmentHandle &InOther ) noexcept;
    FEnvironmentHandle &operator=( FEnvironmentHandle &&InOther ) noexcept;
    ~FEnvironmentHandle () noexcept;

    void Reset () noexcept;
    [[nodiscard]] Bool IsValid () const noexcept;
    [[nodiscard]] FEnvironmentId GetId () const noexcept;

private:

    explicit FEnvironmentHandle ( TSharedPtr<Runtime::Internal::FEnvironmentLeaseState> InState ) noexcept;

private:

    TSharedPtr<Runtime::Internal::FEnvironmentLeaseState> State;
    friend class Runtime::FEngineEnvironmentModule;
};

/**
 * @struct FEnvironmentRef
 * @brief Weak, generation-safe address of one environment instance for queued commands.
 * @details Carries the instance id only: a queued drive or reset never keeps the environment
 *          alive, and a ref whose instance was released is a silent no-op at the provider.
 */
struct FEnvironmentRef final
{
    FEnvironmentRef () noexcept = default;
    FEnvironmentRef ( const FEnvironmentHandle &InHandle ) noexcept;

    [[nodiscard]] Bool IsValid () const noexcept;

    FEnvironmentId Id;
};

/* */

/**
 * @struct FTimeOfDayDesc
 * @brief Authored clock state: one duration on the 24-hour clock, a place, a date, a drift rate.
 * @details Clock is a single duration (14H + 30M): component fields would happily accept
 *          .Hours = 30M or .Hours = { 5 } (5 ns) — one field with strong literals cannot.
 *          Rate is a permanent authored drift (hours per real second): Reset restores the
 *          authored clock and this drift then resumes, unlike the held Drive rates.
 */
struct FTimeOfDayDesc final
{
    HAL::FDuration Clock = 12H;
    Float32 Latitude     = 45.0F; /**< Degrees, -90..+90. */
    UInt32 DayOfYear     = 172U;  /**< 1..366, authored deterministically. */
    Float32 Rate         = 0.0F;  /**< Hours per real second, 0..1000; 0 freezes the sun. */

    /** @return This clock reading normalized onto the 24-hour clock. */
    [[nodiscard]] HAL::FTimeOfDay ResolveClock () const noexcept;
};

/**
 * @enum ESkySource
 * @brief Where the sky dome comes from.
 */
enum class ESkySource : UInt8
{
    Atmosphere, /**< Analytic atmosphere sky computed by the renderer. */
    Cubemap,    /**< HDRI cubemap asset (rejected in MVP, see FEnvironmentDesc). */
};

/**
 * @struct FSkyDesc
 * @brief Authored sky selection.
 * @details Cubemap is an owned string (the descriptor is copied by the provider; a view
 *         would dangle). The cubemap source is rejected by Environment.Create in MVP: the
 *         field exists so the descriptor shape is final when asset-root skies land.
 */
struct FSkyDesc final
{
    ESkySource Source = ESkySource::Atmosphere;
    FString Cubemap{};
    Float32 Turbidity = 2.0F; /**< Haze: 1 crisp .. 10 dusty. */
};

/**
 * @struct FSunDesc
 * @brief Authored sun size and strength; direction and colour are derived from the clock.
 */
struct FSunDesc final
{
    Float32 AngularDiameter = 0.53F; /**< Degrees, (0, 10]. Drives the disc size and penumbra. */
    Float32 Intensity       = 1.0F;  /**< Multiplier on the solar irradiance, finite and >= 0. */
};

/**
 * @struct FCloudsDesc
 * @brief Authored analytic cloud layer.
 * @details WindSpeed is integrated by the provider into a wrapped wind offset: any non-zero
 *          value therefore keeps the image moving and accumulation never converges.
 */
struct FCloudsDesc final
{
    Float32 Coverage  = 0.4F; /**< 0 clear .. 1 overcast. */
    Float32 Density   = 1.0F;
    Float32 Altitude  = 1500.0F; /**< Metres. */
    Float32 Thickness = 1200.0F; /**< Metres (slab thickness actually marched). */
    Float32 WindSpeed = 0.0F;    /**< Metres per second along the layer. */
    UInt32 Seed       = 0U;
};

/**
 * @struct FEnvironmentDesc
 * @brief Inputs for creating the (single) environment of one world.
 * @details Defaults describe a clear midday scene: FEnvironmentDesc{ .World = MyWorld } is
 *          already valid. Exactly one live environment may cover a world; a second creation
 *          is rejected by name until the first lease is released.
 */
struct FEnvironmentDesc final
{
    FWorldHandle World;
    FSkyDesc Sky{};
    FSunDesc Sun{};
    FTimeOfDayDesc Time{};
    FCloudsDesc Clouds{};
};

/**
 * @struct FEnvironmentDriveRequest
 * @brief Command setting the held drive rates of one environment (state, not increments).
 * @details The input system publishes axes only on change (quantised input), so a drive
 *          command stores rates that the provider integrates every frame until the next
 *          Drive or Reset. Rates are absolute: the game scales its axes (e.g. axis * 2 h/s).
 *          Out-of-range rates are clamped to the public bounds (commands have no reply
 *          channel) with a verbose log. Focus loss re-publishes zeroed axes, so held rates
 *          fall back to zero instead of drifting an unfocused window forever.
 */
struct FEnvironmentDriveRequest final
{
    FEnvironmentRef Target;
    Float32 TimeRateHoursPerSecond = 0.0F; /**< Signed; provider clamps to +/-100. */
    Float32 CloudRatePerSecond     = 0.0F; /**< Signed coverage/sec; provider clamps to +/-2. */
};

/**
 * @struct FEnvironmentResetRequest
 * @brief Command restoring one environment to the descriptor it was created with.
 * @details Held drive rates are zeroed; the authored clock and cloud coverage are restored
 *          and the authored drift resumes from there.
 */
struct FEnvironmentResetRequest final
{
    FEnvironmentRef Target;
};

/**
 * @struct FEnvironmentRenderState
 * @brief Bus payload carrying one world's render-facing environment after an authored change.
 * @details Published synchronously by the provider on creation, reset, release (default
 *          daylight) and on every frame tick that changed the clock, coverage or wind
 *          offset. No retention: a session opening later pulls the current state instead.
 */
struct FEnvironmentRenderState final
{
    /** @details Matches FWorldHandle::GetWorldId() (UInt64 — no strong world-id type exists). */
    UInt64 WorldId = 0ULL;
    FRenderEnvironment State;
};

} // namespace Lumen

namespace Lumen
{

namespace Script
{

    /** @brief A Environment lease is a script object; dropping the last value releases it. */
    template <> struct TObjectTraits<Lumen::FEnvironmentHandle>
    {
        static constexpr FStringView Name = "Environment";

        static constexpr TArray<FMethod, 3ULL> Methods{
            MakeMethod<Lumen::FEnvironmentHandle, &Lumen::FEnvironmentHandle::IsValid>( "IsValid" ),
            MakeMethod<Lumen::FEnvironmentHandle, &Lumen::FEnvironmentHandle::GetId>( "GetId" ),
            MakeMethod<Lumen::FEnvironmentHandle, &Lumen::FEnvironmentHandle::Reset>( "Reset" ),
        };
    };

} // namespace Script

} // namespace Lumen

template <> struct Lumen::Runtime::TScriptRefTraits<Lumen::FEnvironmentRef>
{
    using FHandle = Lumen::FEnvironmentHandle;
};

namespace Lumen
{

namespace Topics
{

    namespace Environment
    {

        /**
         * @brief Creates the environment of the descriptor's world.
         * @details One live environment per world: a second creation while the first is
         *          alive is rejected InvalidDesc by name. A failed creation consumes
         *          nothing and may be retried; a closed world is rejected.
         */
        inline constexpr Runtime::TBusRequestTopic<FEnvironmentDesc, Runtime::TRuntimeResult<FEnvironmentHandle>> Create{
            .Name = "Environment.Create",
        };

        /**
         * @brief Command setting the held drive rates of one environment.
         * @details Fire-and-forget: a stale or released target is a documented no-op;
         *          acceptance is observed through RenderStateChanged, never through a reply.
         */
        inline constexpr Runtime::TBusCommandTopic<FEnvironmentDriveRequest> Drive{ .Name = "Environment.Drive" };

        /**
         * @brief Command resetting one environment to its creation descriptor.
         * @details Fire-and-forget, same stale-target contract as Drive.
         */
        inline constexpr Runtime::TBusCommandTopic<FEnvironmentResetRequest> Reset{ .Name = "Environment.Reset" };

        /**
         * @brief Published after every authored environment change, in the same frame tick.
         * @details Carries no retention: subscribers opening a session later must pull the
         *          initial state (the renderer provider does, at OpenSession).
         */
        inline constexpr Runtime::TBusEventTopic<FEnvironmentRenderState> RenderStateChanged{
            .Name = "Environment.RenderStateChanged",
        };

    } // namespace Environment

} // namespace Topics

} // namespace Lumen

namespace std
{

template <> struct hash<Lumen::FEnvironmentId>
{
    [[nodiscard]] Lumen::USize operator()( const Lumen::FEnvironmentId &InId ) const noexcept;
};

} // namespace std

#include "Inline/EnvironmentService.inl"
