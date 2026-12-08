/**
 * @file TriangleActor.cpp
 * @brief Spin integration and transform publication.
 */

#include <TriangleGame/TriangleActor.hpp>
#include <TriangleGame/TriangleMessages.hpp>

#include <Logging/Logger.hpp>
#include <Templates/Optional.hpp>
#include <TriangleGame/TriangleGameModule.hpp>

/**
 * Public
 */

Lumen::TriangleGame::ATriangleActor::ATriangleActor ( ActorID InId, FSpatialRegistry &InRegistry ) noexcept
    : AActor( InId ), Registry( &InRegistry )
{
    /* */
}

/* */

void Lumen::TriangleGame::ATriangleActor::Receive ( const FMessage &InMessage ) noexcept
{
    switch ( InMessage.Type )
    {

        /**
         * INFO: On SetSpin
         */

    case ETriangleMessage::SetSpin:
    {

        /**
         * INFO: Check if the payload is valid
         */

        const TOptional<FTriangleSpinPayload> Payload = InMessage.TryGetPayload<FTriangleSpinPayload>();
        if ( not Payload )
        {
            LUMEN_LOG_WARNING( TriangleLog, "ATriangleActor: SetSpin message carries no FTriangleSpinPayload." );
            break;
        }

        /**
         * INFO: Ensure the payload values are finite
         */

        if ( not std::isfinite( Payload->YawVelocity ) or not std::isfinite( Payload->PitchVelocity ) )
        {
            LUMEN_LOG_WARNING( TriangleLog, "ATriangleActor: refusing non-finite spin velocities." );
            break;
        }

        /**
         * INFO: Set the spin velocities
         */

        YawVelocity   = Payload->YawVelocity;
        PitchVelocity = Payload->PitchVelocity;
        break;
    }

        /**
         * INFO: On ResetSpin
         */

    case ETriangleMessage::ResetSpin:
    {
        /**
         * INFO: Reset the spin velocities
         */

        Yaw = Pitch = YawVelocity = PitchVelocity = 0.0F;
        PublishTransform();
        break;
    }
    default:
        break;
    }
}

/* */

void Lumen::TriangleGame::ATriangleActor::OnTick ( Float64 InDeltaTime ) noexcept
{
    const Float32 Delta         = static_cast<Float32>( InDeltaTime );
    const Float32 PreviousYaw   = Yaw;
    const Float32 PreviousPitch = Pitch;

    Yaw += YawVelocity * Delta;
    Pitch += PitchVelocity * Delta;

    /**
     * INFO: Gameplay policy lives here, not in the input glue.
     */

    if ( Pitch < -MaxPitch )
    {
        Pitch = -MaxPitch;
    }
    else if ( Pitch > MaxPitch )
    {
        Pitch = MaxPitch;
    }

    /**
     * INFO: Publishes only when integration changed the angles: an idle actor
     *       must not pay an atomic update plus dirty marking every tick for
     *       the same transform.
     */

    if ( Yaw != PreviousYaw or Pitch != PreviousPitch )
    {
        PublishTransform();
    }
}

/**
 * Private
 */

void Lumen::TriangleGame::ATriangleActor::PublishTransform () noexcept
{
    Registry->UpdateTransform( GetId(), Maths::FMat4x4f::RotateY( Yaw ) * Maths::FMat4x4f::RotateX( Pitch ) );
}
