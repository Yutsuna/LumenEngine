/**
 * @file OrbitService.hpp
 * @brief Engine orbit camera service: instanced creation and targeted reset over the bus.
 */

#pragma once

#include <Camera/OrbitController.hpp>
#include <Engine/EngineBus.hpp>
#include <Errors/RuntimeError.hpp>
#include <Services/ScriptRef.hpp>
#include <Services/WorldService.hpp>

#include <Memory/SharedPtr.hpp>

namespace Lumen
{

namespace Runtime
{

    class FEngineOrbitModule;

    namespace Internal
    {

        struct FOrbitLeaseState;

    } // namespace Internal

} // namespace Runtime

/**
 * @struct FOrbitId
 * @brief Strong identity of one orbit instance, allocated monotonically by the orbit provider.
 * @details Never reused within a run, so a stale identifier can never alias a later instance.
 */
struct FOrbitId final
{
    constexpr FOrbitId () noexcept = default;
    constexpr explicit FOrbitId ( const UInt64 InValue ) noexcept : Value( InValue )
    {
        /* */
    }

    [[nodiscard]] constexpr Bool IsValid () const noexcept
    {
        return Value != 0ULL;
    }

    [[nodiscard]] constexpr UInt64 GetValue () const noexcept
    {
        return Value;
    }

    constexpr Bool operator==( const FOrbitId & ) const noexcept  = default;
    constexpr auto operator<=>( const FOrbitId & ) const noexcept = default;

private:

    UInt64 Value = 0ULL;
};

/** @brief The empty orbit identity carried by default-constructed handles and refs. */
inline constexpr FOrbitId InvalidOrbitId{};

/**
 * @class FOrbitHandle
 * @brief Copyable lease on one orbit instance; a lease only, operations stay bus topics.
 * @details Copying retains the instance; the last release marks it released and the provider
 *          destroys its camera on its next drain point (immediately at provider stop). Reset
 *          goes through the Orbit.Reset command with an FOrbitRef, never through the handle.
 */
class RUNTIME_EXPORT FOrbitHandle final
{
public:

    FOrbitHandle () noexcept = default;
    FOrbitHandle ( const FOrbitHandle &InOther ) noexcept;
    FOrbitHandle ( FOrbitHandle &&InOther ) noexcept;
    FOrbitHandle &operator=( const FOrbitHandle &InOther ) noexcept;
    FOrbitHandle &operator=( FOrbitHandle &&InOther ) noexcept;
    ~FOrbitHandle () noexcept;

    void Reset () noexcept;
    [[nodiscard]] Bool IsValid () const noexcept;
    [[nodiscard]] FOrbitId GetId () const noexcept;

private:

    explicit FOrbitHandle ( TSharedPtr<Runtime::Internal::FOrbitLeaseState> InState ) noexcept;

private:

    TSharedPtr<Runtime::Internal::FOrbitLeaseState> State;
    friend class Runtime::FEngineOrbitModule;
};

/**
 * @struct FOrbitRef
 * @brief Weak, generation-safe address of one orbit instance for queued commands.
 * @details Carries the instance id only: a queued reset never keeps the orbit alive, and a ref
 *          whose instance was released is a silent no-op at the provider.
 */
struct FOrbitRef final
{
    FOrbitRef () noexcept = default;
    FOrbitRef ( const FOrbitHandle &InHandle ) noexcept;

    [[nodiscard]] Bool IsValid () const noexcept
    {
        return Id.IsValid();
    }

    FOrbitId Id;
};

/* */

/**
 * @struct FOrbitDesc
 * @brief Inputs for creating one orbit camera in a world.
 * @details The initial camera state defaults are owned by FOrbitCameraState (single source);
 *          only the framing the game authors (distance, target) needs naming. The aspect
 *          ratio is not part of the descriptor: the provider seeds it from the latest
 *          Window.Extent (1:1 until the first extent arrives).
 */
struct FOrbitDesc final
{
    FWorldHandle World;
    FOrbitCameraState InitialState;
    Float32 FieldOfViewDegrees = 46.0F;
    Float32 NearPlane          = 0.1F;
    Float32 FarPlane           = 1000.0F;
};

/**
 * @struct FOrbitResetRequest
 * @brief Targeted reset command payload: the weak ref of the orbit to reset.
 */
struct FOrbitResetRequest final
{
    FOrbitRef Target;
};

} // namespace Lumen

namespace Lumen
{

namespace Script
{

    /** @brief A Orbit lease is a script object; dropping the last value releases it. */
    template <> struct TObjectTraits<Lumen::FOrbitHandle>
    {
        static constexpr FStringView Name = "Orbit";

        static constexpr TArray<FMethod, 3ULL> Methods{
            MakeMethod<Lumen::FOrbitHandle, &Lumen::FOrbitHandle::IsValid>( "IsValid" ),
            MakeMethod<Lumen::FOrbitHandle, &Lumen::FOrbitHandle::GetId>( "GetId" ),
            MakeMethod<Lumen::FOrbitHandle, &Lumen::FOrbitHandle::Reset>( "Reset" ),
        };
    };

} // namespace Script

} // namespace Lumen

template <> struct Lumen::Runtime::TScriptRefTraits<Lumen::FOrbitRef>
{
    using FHandle = Lumen::FOrbitHandle;
};

namespace Lumen
{

namespace Topics
{

    namespace Orbit
    {

        /**
         * @brief Creates one orbit camera instance in the descriptor's world.
         * @details Any number of instances may coexist (across worlds or within one). A failed
         *          creation consumes nothing and may be retried; a closed world is rejected.
         */
        inline constexpr Runtime::TBusRequestTopic<FOrbitDesc, Runtime::TRuntimeResult<FOrbitHandle>> Create{
            .Name = "Orbit.Create" };

        /**
         * @brief Command resetting the referenced orbit to its initial state.
         * @details Fire-and-forget: a stale or released target is a documented no-op; acceptance
         *          is observed through the camera itself, never through a reply.
         */
        inline constexpr Runtime::TBusCommandTopic<FOrbitResetRequest> Reset{ .Name = "Orbit.Reset" };

    } // namespace Orbit

} // namespace Topics

} // namespace Lumen

namespace std
{

template <> struct hash<Lumen::FOrbitId>
{
    [[nodiscard]] Lumen::USize operator()( const Lumen::FOrbitId &InId ) const noexcept;
};

} // namespace std

#include "Inline/OrbitService.inl"
