/**
 * @file ActorLifecycle.hpp
 * @brief Actor lifecycle, tick and structured error contracts.
 */

#pragma once

#include <Core/CoreTypes.hpp>
#include <SceneExport.hpp>

#include <Templates/Expected.hpp>

namespace Lumen
{

/**
 * @enum EActorLifecycle
 * @brief Logical actor lifetime, independent from its C++ storage lifetime.
 */
enum class EActorLifecycle : UInt8
{
    Spawning,
    Active,
    PendingKill,
    Retired,
};

/**
 * @enum EActorTickPhase
 * @brief Explicit world dispatch phase selected by an actor.
 */
enum class EActorTickPhase : UInt8
{
    FixedUpdate,
    PreUpdate,
    Update,
    PostUpdate,
};

/**
 * @enum EActorSendError
 * @brief Structured actor routing and dead-letter reasons.
 */
enum class EActorSendError : UInt8
{
    InvalidActor,
    UnknownActor,
    StaleActor,
    ActorRetiring,
    MailboxFull,
    OutboxFull,
    DeferredQueueFull,
    WorldClosed,
    Count,
};

/**
 * @enum EActorSpawnError
 * @brief Structured failures accepted by fallible spawn operations.
 */
enum class EActorSpawnError : UInt8
{
    RegistryExhausted,
    RegistrationFailed,
    WorldCapacityExceeded,
    DeferredQueueFull,
    WorldClosed,
    SpatialRegistrationFailed,
    InvalidSpawnDesc,
    MeshCapacityExceeded,
};

/**
 * @enum EWorldRenderContentError
 * @brief Structured failures accepted by the world's control-time authored-content operations.
 * @details Mesh attachment is the only operation reporting NotSpatial or InvalidGeometry; light
 *          records report only WorldClosed, UnknownActor and CapacityExceeded. Both operations replace an
 *          existing record for the same actor instead of accumulating duplicates.
 */
enum class EWorldRenderContentError : UInt8
{
    WorldClosed,
    UnknownActor,
    NotSpatial,
    InvalidGeometry,
    CapacityExceeded,
};

/**
 * @brief Converts an authored-content failure into a spawn failure (ADL hook for the propagation macros).
 * @details Both error types are public Scene contracts, so the overload lives here and descriptive
 *          spawn shares one conversion instead of folding the enum by hand.
 */
[[nodiscard]] SCENE_EXPORT EActorSpawnError ConvertError ( Internal::TErrorTag<EActorSpawnError> InTag,
                                                           EWorldRenderContentError InError ) noexcept;

/**
 * @enum EActorDestroyError
 * @brief Structured failures accepted by fallible destroy operations.
 */
enum class EActorDestroyError : UInt8
{
    InvalidActor,
    UnknownActor,
    ActorRetiring,
    DeferredQueueFull,
    PartitionJournalFull,
    WorldClosed,
};

} // namespace Lumen
