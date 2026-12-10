/**
 * @file OrbitController.hpp
 * @brief Generic orbital camera state, math and actor-message publication.
 */

#pragma once

#include <Camera/CameraActor.hpp>
#include <Maths/Vec.hpp>
#include <Messages/EngineMessageTypes.hpp>
#include <SceneExport.hpp>
#include <World/World.hpp>

namespace Lumen
{

/**
 * @struct FOrbitCameraState
 * @brief Yaw, pitch, distance and fixed orbit target.
 */
struct SCENE_EXPORT FOrbitCameraState
{
    Float32 Yaw          = 0.45F;
    Float32 Pitch        = 0.22F;
    Float32 Distance     = 7.2F;
    Maths::FVec3f Target = Maths::FVec3f( 0.0F, 1.05F, 0.0F );
};

/**
 * @struct FOrbitCameraBasis
 * @brief Orthonormal camera basis and world position.
 */
struct SCENE_EXPORT FOrbitCameraBasis
{
    Maths::FVec3f Position;
    Maths::FVec3f Forward;
    Maths::FVec3f Right;
    Maths::FVec3f Up;
};

[[nodiscard]] SCENE_EXPORT FOrbitCameraState ApplyOrbitDrag ( const FOrbitCameraState &InState,
                                                              Float32 InDeltaX,
                                                              Float32 InDeltaY ) noexcept;
[[nodiscard]] SCENE_EXPORT FOrbitCameraState ApplyOrbitZoom ( const FOrbitCameraState &InState, Float32 InWheelDelta ) noexcept;
[[nodiscard]] SCENE_EXPORT FOrbitCameraBasis ComputeOrbitCamera ( const FOrbitCameraState &InState ) noexcept;

/**
 * @struct FOrbitControllerDesc
 * @brief Projection and initial-state policy independent of operating-system input.
 */
struct SCENE_EXPORT FOrbitControllerDesc
{
    FOrbitCameraState InitialState;
    Float32 FieldOfViewDegrees = 46.0F;
    Float32 NearPlane          = 0.1F;
    Float32 FarPlane           = 1000.0F;
};

/**
 * @enum EOrbitControllerError
 * @brief Initialization failures translated by an application into its own error domain.
 */
enum class EOrbitControllerError : UInt8
{
    InvalidAspectRatio,
    SpawnFailed,
    TransformRegistrationFailed,
    CameraRegistrationFailed,
    SnapshotFailed,
};

/**
 * @class FOrbitController
 * @brief Owns orbital policy while the caller retains ownership of the world and journal.
 */
class SCENE_EXPORT FOrbitController final
{
public:

    /**
     * @brief Spawns and registers the camera actor for this controller.
     * @details Call exactly once per controller: a second call spawns another camera. As a documented
     *          side effect, a successful call also publishes a render snapshot, so a world with render
     *          extraction enabled exposes the new camera immediately, before the next tick; a snapshot
     *          capacity failure therefore fails initialization with `SnapshotFailed`. On any failure
     *          after the spawn, the spawned camera is destroyed again (rollback) before the error is
     *          returned, so no active camera remains registered; failures are reported only through
     *          the returned error, never logged here.
     */
    [[nodiscard]] TExpected<void, EOrbitControllerError> Initialize ( FWorld &InWorld,
                                                                      FWorldIngressJournal &InJournal,
                                                                      Float32 InAspectRatio,
                                                                      const FOrbitControllerDesc &InDesc = {} ) noexcept;

    /**
     * @brief Destroys the registered camera, if any, and clears membership pointers.
     */
    void Shutdown () noexcept;

    [[nodiscard]] TExpected<void, EWorldIngressError> Drag ( Float32 InDeltaX, Float32 InDeltaY ) noexcept;
    [[nodiscard]] TExpected<void, EWorldIngressError> Zoom ( Float32 InWheelDelta ) noexcept;
    [[nodiscard]] TExpected<void, EWorldIngressError> Reset () noexcept;
    [[nodiscard]] TExpected<void, EWorldIngressError> Resize ( Float32 InAspectRatio ) noexcept;

    [[nodiscard]] const FOrbitCameraState &GetState () const noexcept;
    [[nodiscard]] FActorId GetCameraId () const noexcept;

private:

    [[nodiscard]] TExpected<void, EWorldIngressError> PublishPose () noexcept;
    [[nodiscard]] TExpected<void, EWorldIngressError> PublishParams ( Float32 InAspectRatio ) noexcept;

private:

    FWorld *World                 = nullptr;
    FWorldIngressJournal *Journal = nullptr;
    ACameraActor *CameraActor     = nullptr;
    FActorId Camera               = InvalidActorId;
    FOrbitControllerDesc Desc;
    FOrbitCameraState State;
};

} // namespace Lumen
