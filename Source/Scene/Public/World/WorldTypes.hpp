/**
 * @file WorldTypes.hpp
 * @brief World execution configuration and phase completion contracts.
 */

#pragma once

#include <Actor/ActorLifecycle.hpp>
#include <SceneExport.hpp>

#include <Rendering/RenderSnapshotTypes.hpp>
#include <Replication/ReplicationTypes.hpp>
#include <Templates/Expected.hpp>
#include <Templates/Optional.hpp>
#include <WorldPartition/WorldPartitionTypes.hpp>

namespace Lumen
{

/**
 * @enum EWorldTickError
 * @brief Structured world execution capacity failures.
 */
enum class EWorldTickError : UInt8
{
    ExecutorUnavailable,
    PhaseCapacityExceeded,
    EmissionCapacityExceeded,
    FixedStepLimitExceeded,
    WorldCapacityExceeded,
    InvalidDeltaTime,
};

/**
 * @enum ETickFailurePolicy
 * @brief What the Runtime world provider does after a failed world tick.
 */
enum class ETickFailurePolicy : UInt8
{
    RequestExit,
    Continue,
};

/**
 * @enum EWorldDescError
 * @brief Descriptor validation failures of FWorldDesc::Validate.
 */
enum class EWorldDescError : UInt8
{
    CapacityOutOfRange,
    InvalidTickFailurePolicy,
};

/** @brief Allocation sanity bound for every fixed reserve taken at FWorld construction. */
inline constexpr USize MaxWorldCapacity = 1000000ULL;

/**
 * @brief Upper bound for executor worker threads.
 * @details Far above any useful pool size: thread creation is the failure mode being gated,
 *          so workers get their own bound instead of the record-capacity bound.
 */
inline constexpr UInt32 MaxWorldWorkers = 256U;

/**
 * @struct FWorldRenderDesc
 * @brief Optional render capacities of a world; zero fields derive from the resolved neighbours.
 */
struct SCENE_EXPORT FWorldRenderDesc final
{
    USize TransformCapacity = 0ULL;
    USize MeshCapacity      = 0ULL;
    USize CameraCapacity    = 4ULL;
    USize LightCapacity     = 0ULL;

    [[nodiscard]] constexpr FRenderSnapshotCapacities Resolve ( const USize InMaxActors ) const noexcept
    {
        const USize ResolvedTransform = TransformCapacity != 0ULL ? TransformCapacity : InMaxActors;
        return {
            .TransformCapacity = ResolvedTransform,
            .MeshCapacity      = MeshCapacity != 0ULL ? MeshCapacity : ResolvedTransform,
            .CameraCapacity    = CameraCapacity != 0ULL ? CameraCapacity : 4ULL,
            .LightCapacity     = LightCapacity,
        };
    }
};

/**
 * @struct FWorldDesc
 * @brief Fixed capacities and worker configuration of a world.
 */
struct SCENE_EXPORT FWorldDesc
{
    UInt32 WorkerCount            = 1U;
    UInt32 MaxFixedStepsPerTick   = 8U;
    USize MaxActors               = 1024ULL;
    USize DeferredCommandCapacity = 1024ULL;
    USize ActorOutboxCapacity     = 16ULL;
    USize EmissionCapacity        = 4096ULL;

    /**
     * @brief Fixed hierarchy node capacity; zero leaves the spatial hierarchy disabled.
     * @details Reserved once at World construction. Registration is opt-in so existing worlds keep their M0-M7 behaviour.
     */
    USize HierarchyCapacity = 0ULL;

    Float64 FixedDeltaTime = 0.0;

    /** @brief Explicit world identity; zero asks FWorld to allocate a process-unique non-zero ID. */
    UInt64 WorldId = 0ULL;

    /**
     * @brief Render capacities reserved in every snapshot slot.
     * @details Engaged (the default) enables automatic extraction with the zero fields derived by
     *          FWorldRenderDesc::Resolve; empty disables extraction entirely.
     */
    TOptional<FWorldRenderDesc> Rendering{ FWorldRenderDesc{} };

    /** @brief Provider reaction to a failed tick; the engine default is fail-fast. */
    ETickFailurePolicy TickFailurePolicy = ETickFailurePolicy::RequestExit;

    /** @return CapacityOutOfRange when a resolved capacity exceeds MaxWorldCapacity, InvalidTickFailurePolicy for an unknown
     * policy. */
    [[nodiscard]] TExpected<void, EWorldDescError> Validate () const noexcept;

    /**
     * @brief Opt-in replication capacities and authority role; all-zero MaxActors leaves replication disabled.
     * @details Collaborators are injected later by InitializeReplication, never created by the world itself.
     */
    FReplicationConfig ReplicationConfig{};
    EActorRole ReplicationRole = EActorRole::Standalone;

    /**
     * @brief Opt-in logical partition capacities; an all-zero configuration leaves partitioning disabled.
     * @details A partial configuration is rejected at construction and the world stays unpartitioned.
     */
    FWorldPartitionConfig PartitionConfig{};
};

/**
 * @struct FWorldFrameContext
 * @brief Immutable context copied into each actor task.
 */
struct SCENE_EXPORT FWorldFrameContext
{
    UInt64 FrameIndex     = 0ULL;
    UInt64 FixedStepIndex = 0ULL;
    USize TaskCount       = 0ULL;
    EActorTickPhase Phase = EActorTickPhase::Update;
};

/**
 * @struct FWorldPhaseCompletion
 * @brief CPU-fence completion token for one dispatched phase.
 */
struct SCENE_EXPORT FWorldPhaseCompletion
{
    FWorldFrameContext Context;
    USize CompletedTaskCount = 0ULL;
    Bool bCapacityError      = false;
};

/**
 * @struct FWorldTickResult
 * @brief Observable work committed by one world tick.
 */
struct SCENE_EXPORT FWorldTickResult
{
    UInt64 FrameIndex         = 0ULL;
    UInt32 FixedStepsExecuted = 0U;
    USize DispatchedTaskCount = 0ULL;
    USize RoutedMessageCount  = 0ULL;
    FWorldPhaseCompletion LastPhase;
};

} // namespace Lumen
