/**
 * @file WorldService.inl
 * @brief Template forwarding of the spatial spawn recipe on FWorldHandle.
 */

#pragma once

template <typename ActorType, typename... Args>
Lumen::TExpected<Lumen::TSharedRef<ActorType>, Lumen::EActorSpawnError>
Lumen::FWorldHandle::TrySpawnSpatialActor ( const Maths::FMat4x4f &InInitialTransform, Args &&...InArgs ) noexcept
{
    if ( not IsValid() ) [[unlikely]]
    {
        return MakeUnexpected( EActorSpawnError::WorldClosed );
    }

    /**
     * INFO: Retain the lease for the call duration: the spawn runs the actor's BeginPlay, and a
     *       reentrant Reset of this handle must not destroy the world mid-forward.
     */
    const TSharedPtr<Runtime::Internal::FWorldLease> RetainedLease = GetLease();
    FWorld *const World                                            = Get();
    if ( World == nullptr ) [[unlikely]]
    {
        return MakeUnexpected( EActorSpawnError::WorldClosed );
    }
    return World->TrySpawnSpatialActor<ActorType>( InInitialTransform, std::forward<Args>( InArgs )... );
}
