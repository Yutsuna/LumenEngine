/**
 * @file TriangleActor.cpp
 * @brief Spin integration and pose publication.
 */

#include <TriangleGame/TriangleActor.hpp>

#include <Maths/Scalar.hpp>

/**
 * Public
 */

void Lumen::TriangleGame::ATriangleActor::OnSpawn () noexcept
{
    /**
     * INFO: Initial state. The world drains this event at the first fence and the bus relay
     *       publishes it after the tick; late relays replay it from the per-actor cache.
     */
    Emit( FSpinChanged{} );
}

/* */

void Lumen::TriangleGame::ATriangleActor::OnTick ( const Float32 InDelta ) noexcept
{
    /**
     * INFO: An idle actor skips matrix construction and render publication.
     */
    if ( YawVelocity == 0.0F and PitchVelocity == 0.0F )
    {
        return;
    }

    Yaw   = Maths::WrapAngle( Yaw + YawVelocity * InDelta );
    Pitch = Maths::Clamp( Pitch + PitchVelocity * InDelta, -MaxPitch, MaxPitch );
    PublishPose();
}

/* */

void Lumen::TriangleGame::ATriangleActor::Handle ( const FSetSpin &InCommand ) noexcept
{
    const Float32 NewYawVelocity   = InCommand.Yaw * SpinSpeed;
    const Float32 NewPitchVelocity = InCommand.Pitch * SpinSpeed;

    /**
     * INFO: Exact comparison is intentional: velocities come from quantised input, and the check
     *       only avoids emitting an event that says nothing new.
     */
    if ( NewYawVelocity == YawVelocity and NewPitchVelocity == PitchVelocity )
    {
        return;
    }

    YawVelocity   = NewYawVelocity;
    PitchVelocity = NewPitchVelocity;
    Emit( FSpinChanged{ .YawVelocity = YawVelocity, .PitchVelocity = PitchVelocity } );
}

/* */

void Lumen::TriangleGame::ATriangleActor::Handle ( const FResetPose & ) noexcept
{
    Yaw   = 0.0F;
    Pitch = 0.0F;
    PublishPose();
}

/**
 * Private
 */

void Lumen::TriangleGame::ATriangleActor::PublishPose () noexcept
{
    /**
     * INFO: SetTransform drops identical matrices, avoiding a redundant registry update and snapshot publication.
     */
    SetTransform( Maths::FMat4x4f::RotateY( Yaw ) * Maths::FMat4x4f::RotateX( Pitch ) );
}
