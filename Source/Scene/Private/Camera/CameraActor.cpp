/**
 * @file CameraActor.cpp
 * @brief Implements the generic typed camera actor.
 */

#include <Camera/CameraActor.hpp>

#include <Logging/Logger.hpp>
#include <Maths/Scalar.hpp>
#include <Meta/Reflection.hpp>

/**
 * Public
 */

Lumen::ACameraActor::ACameraActor ( const FActorContext &InContext, FCameraComponentRegistry &InCameras ) noexcept
    : TSpatialActor( InContext ), Cameras( &InCameras )
{
    /* */
}

/* */

void Lumen::ACameraActor::Handle ( const FCameraPosePayload &InPose ) noexcept
{
    PublishPose( InPose.WorldTransform );
}

/* */

void Lumen::ACameraActor::Handle ( const FCameraLookAtPayload &InLookAt ) noexcept
{
    const Maths::FVec3f Forward = ( InLookAt.Target - InLookAt.Eye ).Normalize();
    const Maths::FVec3f Right   = Forward.Cross( InLookAt.Up ).Normalize();
    const Maths::FVec3f Up      = Right.Cross( Forward );

    /**
     * INFO: The camera basis stores R, U and F as columns plus Eye in column 3 (same basis as the orbit
     *       controller).
     */
    Maths::FMat4x4f WorldTransform = Maths::FMat4x4f::Identity();
    WorldTransform[0].Data[0]      = Right.X;
    WorldTransform[0].Data[1]      = Right.Y;
    WorldTransform[0].Data[2]      = Right.Z;
    WorldTransform[1].Data[0]      = Up.X;
    WorldTransform[1].Data[1]      = Up.Y;
    WorldTransform[1].Data[2]      = Up.Z;
    WorldTransform[2].Data[0]      = Forward.X;
    WorldTransform[2].Data[1]      = Forward.Y;
    WorldTransform[2].Data[2]      = Forward.Z;
    WorldTransform[3].Data[0]      = InLookAt.Eye.X;
    WorldTransform[3].Data[1]      = InLookAt.Eye.Y;
    WorldTransform[3].Data[2]      = InLookAt.Eye.Z;

    PublishPose( WorldTransform );
}

/* */

void Lumen::ACameraActor::Handle ( const FCameraParamsPayload &InParams ) noexcept
{
    const Float32 FovRadians = InParams.FieldOfViewDegrees * Maths::DegToRad<Float32>;
    const Maths::FMat4x4f Projection =
        Maths::FMat4x4f::Perspective( FovRadians, InParams.AspectRatio, InParams.NearPlane, InParams.FarPlane );
    if ( const TExpected<void, ECameraComponentError> Result = Cameras->SetProjection( GetId(), Projection ); not Result )
    {
        LUMEN_LOG_WARNING( LogCamera, "ACameraActor: projection update rejected (error {}).",
                           Lumen::Meta::EnumName( Result.Error() ) );
    }
    if ( const TExpected<void, ECameraComponentError> Result =
             Cameras->SetClipping( GetId(), InParams.NearPlane, InParams.FarPlane, FRenderViewport{} );
         not Result )
    {
        LUMEN_LOG_WARNING( LogCamera, "ACameraActor: clipping update rejected (error {}).",
                           Lumen::Meta::EnumName( Result.Error() ) );
    }
}

/* */

void Lumen::ACameraActor::Handle ( const FCameraActivePayload &InActive ) noexcept
{
    const ERenderCameraFlags Flags = InActive.bActive ? ERenderCameraFlags::Active : ERenderCameraFlags::None;
    if ( const TExpected<void, ECameraComponentError> Result = Cameras->SetFlags( GetId(), Flags ); not Result )
    {
        LUMEN_LOG_WARNING( LogCamera, "ACameraActor: flags update rejected (error {}).",
                           Lumen::Meta::EnumName( Result.Error() ) );
    }
}

/**
 * Private
 */

void Lumen::ACameraActor::PublishPose ( const Maths::FMat4x4f &InWorldTransform ) noexcept
{
    const Maths::FVec3f Eye =
        Maths::FVec3f{ InWorldTransform[3].Data[0], InWorldTransform[3].Data[1], InWorldTransform[3].Data[2] };
    const Maths::FVec3f Forward =
        Maths::FVec3f{ InWorldTransform[2].Data[0], InWorldTransform[2].Data[1], InWorldTransform[2].Data[2] };
    const Maths::FVec3f Up =
        Maths::FVec3f{ InWorldTransform[1].Data[0], InWorldTransform[1].Data[1], InWorldTransform[1].Data[2] };
    const Maths::FMat4x4f View = Maths::FMat4x4f::LookAt( Eye, Eye + Forward, Up );

    SetTransform( InWorldTransform );
    if ( const TExpected<void, ECameraComponentError> Result = Cameras->SetView( GetId(), View ); not Result )
    {
        LUMEN_LOG_WARNING( LogCamera, "ACameraActor: view publication rejected (error {}).",
                           Lumen::Meta::EnumName( Result.Error() ) );
    }
}
