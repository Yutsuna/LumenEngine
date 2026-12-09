/**
 * @file OrbitController.cpp
 * @brief Orbital camera math and generic camera actor publication.
 */

#include <Camera/OrbitController.hpp>

#include <Actor/ActorLifecycle.hpp>
#include <Camera/CameraTypes.hpp>
#include <Logging/Logger.hpp>
#include <Maths/Scalar.hpp>
#include <Meta/Reflection.hpp>

/**
 * Private
 */

namespace
{

void RollbackSpawnedCamera ( Lumen::FWorld &InWorld, const Lumen::ActorID InCamera ) noexcept
{
    /**
     * INFO: A failed initialization must not leave the spawned camera registered, or a caller retry
     *       would spawn a second active camera. The rollback failure has no error channel of its own,
     *       so its warning is the terminal log for that sub-operation only.
     */
    const Lumen::TExpected<void, Lumen::EActorDestroyError> Destroyed = InWorld.TryDestroyActor( InCamera );
    if ( not Destroyed ) [[unlikely]]
    {
        LUMEN_LOG_WARNING( Lumen::LogCamera, "FOrbitController::Initialize: spawned camera rollback destroy failed (error {}).",
                           Lumen::Meta::EnumName( Destroyed.Error() ) );
    }
}

} // namespace

/**
 * Public
 */

Lumen::FOrbitCameraState
Lumen::ApplyOrbitDrag ( const FOrbitCameraState &InState, const Float32 InDeltaX, const Float32 InDeltaY ) noexcept
{
    constexpr Float32 Sensitivity = 0.0055F;
    constexpr Float32 MinPitch    = 0.04F;
    constexpr Float32 MaxPitch    = Maths::Pi<Float32> * 0.47F;

    FOrbitCameraState Result = InState;
    Result.Yaw               = InState.Yaw - ( InDeltaX * Sensitivity );
    Result.Pitch             = Maths::Clamp( InState.Pitch + ( InDeltaY * Sensitivity ), MinPitch, MaxPitch );
    return Result;
}

/* */

Lumen::FOrbitCameraState Lumen::ApplyOrbitZoom ( const FOrbitCameraState &InState, const Float32 InWheelDelta ) noexcept
{
    constexpr Float32 ZoomSpeed   = 0.0012F;
    constexpr Float32 MinDistance = 2.2F;
    constexpr Float32 MaxDistance = 18.0F;

    FOrbitCameraState Result = InState;
    Result.Distance = Maths::Clamp( InState.Distance * Maths::Exp( InWheelDelta * ZoomSpeed ), MinDistance, MaxDistance );
    return Result;
}

/* */

Lumen::FOrbitCameraBasis Lumen::ComputeOrbitCamera ( const FOrbitCameraState &InState ) noexcept
{
    const Float32 CosPitch = Maths::Cos( InState.Pitch );
    const Float32 SinPitch = Maths::Sin( InState.Pitch );
    const Float32 CosYaw   = Maths::Cos( InState.Yaw );
    const Float32 SinYaw   = Maths::Sin( InState.Yaw );

    FOrbitCameraBasis Basis;
    Basis.Position = Maths::FVec3f( InState.Target.X + ( InState.Distance * CosPitch * SinYaw ),
                                    InState.Target.Y + ( InState.Distance * SinPitch ),
                                    InState.Target.Z + ( InState.Distance * CosPitch * CosYaw ) );
    Basis.Forward  = ( InState.Target - Basis.Position ).Normalize();
    Basis.Right    = Basis.Forward.Cross( Maths::FVec3f( 0.0F, 1.0F, 0.0F ) ).Normalize();
    Basis.Up       = Basis.Right.Cross( Basis.Forward ).Normalize();
    return Basis;
}

/* */

Lumen::TExpected<void, Lumen::EOrbitControllerError> Lumen::FOrbitController::Initialize (
    FWorld &InWorld, FWorldIngressJournal &InJournal, const Float32 InAspectRatio, const FOrbitControllerDesc &InDesc ) noexcept
{
    if ( InAspectRatio <= 0.0F )
    {
        return MakeUnexpected( EOrbitControllerError::InvalidAspectRatio );
    }
    World       = &InWorld;
    Journal     = &InJournal;
    Desc        = InDesc;
    State       = InDesc.InitialState;
    CameraActor = nullptr;
    Camera      = InvalidActorID;

    const FOrbitCameraBasis Basis = ComputeOrbitCamera( State );
    const FCameraComponentDesc CameraDesc{
        .View       = Maths::FMat4x4f::LookAt( Basis.Position, State.Target, Basis.Up ),
        .Projection = Maths::FMat4x4f::Perspective( Desc.FieldOfViewDegrees * Maths::DegToRad<Float32>, InAspectRatio,
                                                    Desc.NearPlane, Desc.FarPlane ),
        .NearPlane  = Desc.NearPlane,
        .FarPlane   = Desc.FarPlane,
        .Flags      = ERenderCameraFlags::Active,
    };

    const TExpected<TSharedRef<ACameraActor>, EActorSpawnError> SpawnedCamera =
        World->TrySpawnActor<ACameraActor>( World->GetCameraRegistry() );
    if ( not SpawnedCamera )
    {
        return MakeUnexpected( EOrbitControllerError::SpawnFailed );
    }
    CameraActor = ( *SpawnedCamera ).Get();
    Camera      = CameraActor->GetId();
    if ( const TExpected<void, ESpatialRegistryError> Registered = World->GetSpatialRegistry().TryRegisterSpatialEntity( Camera );
         not Registered )
    {
        RollbackSpawnedCamera( InWorld, Camera );
        return MakeUnexpected( EOrbitControllerError::TransformRegistrationFailed );
    }
    if ( const TExpected<void, ECameraComponentError> Added = World->TryAddCameraComponent( Camera, CameraDesc ); not Added )
    {
        RollbackSpawnedCamera( InWorld, Camera );
        return MakeUnexpected( EOrbitControllerError::CameraRegistrationFailed );
    }

    const FCameraLookAtPayload InitialLookAt{ .Eye = Basis.Position, .Target = State.Target, .Up = Basis.Up };
    CameraActor->Receive( FMessage::Make<FCameraLookAtPayload>( InvalidActorID, InitialLookAt ) );
    if ( const TExpected<FRenderSnapshotHeader, FRenderSnapshotError> Snapshot = World->PublishRenderSnapshot(); not Snapshot )
    {
        RollbackSpawnedCamera( InWorld, Camera );
        return MakeUnexpected( EOrbitControllerError::SnapshotFailed );
    }
    return {};
}

/* */

void Lumen::FOrbitController::Shutdown () noexcept
{
    if ( World != nullptr and Camera != InvalidActorID )
    {
        if ( const TExpected<void, Lumen::EActorDestroyError> Destroyed = World->TryDestroyActor( Camera ); not Destroyed )
        {
            LUMEN_LOG_WARNING( Lumen::LogCamera, "FOrbitController::Shutdown: camera destroy failed (error {}).",
                               Lumen::Meta::EnumName( Destroyed.Error() ) );
        }
    }
    World       = nullptr;
    Journal     = nullptr;
    CameraActor = nullptr;
    Camera      = InvalidActorID;
}

/* */

Lumen::TExpected<void, Lumen::EWorldIngressError> Lumen::FOrbitController::Drag ( const Float32 InDeltaX,
                                                                                  const Float32 InDeltaY ) noexcept
{
    if ( InDeltaX == 0.0F and InDeltaY == 0.0F )
    {
        return {};
    }
    State = ApplyOrbitDrag( State, InDeltaX, InDeltaY );
    return PublishPose();
}

/* */

Lumen::TExpected<void, Lumen::EWorldIngressError> Lumen::FOrbitController::Zoom ( const Float32 InWheelDelta ) noexcept
{
    State = ApplyOrbitZoom( State, InWheelDelta );
    return PublishPose();
}

/* */

Lumen::TExpected<void, Lumen::EWorldIngressError> Lumen::FOrbitController::Reset () noexcept
{
    State = Desc.InitialState;
    return PublishPose();
}

/* */

Lumen::TExpected<void, Lumen::EWorldIngressError> Lumen::FOrbitController::Resize ( const Float32 InAspectRatio ) noexcept
{
    return PublishParams( InAspectRatio );
}

/* */

const Lumen::FOrbitCameraState &Lumen::FOrbitController::GetState () const noexcept
{
    return State;
}

/* */

Lumen::ActorID Lumen::FOrbitController::GetCameraId () const noexcept
{
    return Camera;
}

/* */

Lumen::TExpected<void, Lumen::EWorldIngressError> Lumen::FOrbitController::PublishPose () noexcept
{
    if ( World == nullptr or Journal == nullptr )
    {
        return MakeUnexpected( EWorldIngressError::FrameOrderViolation );
    }
    const FOrbitCameraBasis Basis = ComputeOrbitCamera( State );
    const FCameraLookAtPayload LookAt{ .Eye = Basis.Position, .Target = State.Target, .Up = Basis.Up };
    return Journal->AppendMessage( World->GetFrameIndex() + 1ULL, Camera, InvalidActorID,
                                   FMessage::Make<FCameraLookAtPayload>( InvalidActorID, LookAt ) );
}

/* */

Lumen::TExpected<void, Lumen::EWorldIngressError> Lumen::FOrbitController::PublishParams ( const Float32 InAspectRatio ) noexcept
{
    if ( World == nullptr or Journal == nullptr or InAspectRatio <= 0.0F )
    {
        return MakeUnexpected( EWorldIngressError::FrameOrderViolation );
    }
    const FCameraParamsPayload Params{ .FieldOfViewDegrees = Desc.FieldOfViewDegrees,
                                       .AspectRatio        = InAspectRatio,
                                       .NearPlane          = Desc.NearPlane,
                                       .FarPlane           = Desc.FarPlane };
    return Journal->AppendMessage( World->GetFrameIndex() + 1ULL, Camera, InvalidActorID,
                                   FMessage::Make<FCameraParamsPayload>( InvalidActorID, Params ) );
}
