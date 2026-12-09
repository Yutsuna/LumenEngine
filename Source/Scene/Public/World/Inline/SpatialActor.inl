/**
 * @file SpatialActor.inl
 * @brief Spatial actor inline implementation.
 */

#pragma once

#include <World/SpatialActor.hpp>

/**
 * Public
 */

inline Lumen::FActorContext::FActorContext ( const ActorID InId, FSpatialRegistry &InSpatialRegistry ) noexcept
    : Id( InId ), SpatialRegistry( InSpatialRegistry )
{
    /* */
}

/**
 *
 */

template <typename TDerived>
Lumen::TSpatialActor<TDerived>::TSpatialActor ( const FActorContext &InContext ) noexcept
    : TActor<TDerived>( InContext.Id ), Registry( InContext.SpatialRegistry )
{
    /* */
}

/**
 * Protected
 */

template <typename TDerived> void Lumen::TSpatialActor<TDerived>::SetTransform ( const Maths::FMat4x4f &InTransform ) noexcept
{
    if ( bHasTransform and InTransform == LastTransform ) [[unlikely]]
    {
        return;
    }

    /**
     * INFO: Record the deduplication state only when the registry accepted the write: a transform published
     *       before spatial registration (plain TrySpawnActor of a TSpatialActor, registered manually later)
     *       must be re-publishable instead of being suppressed as an identical duplicate.
     */
    if ( Registry.UpdateTransform( this->GetId(), InTransform ) )
    {
        LastTransform = InTransform;
        bHasTransform = true;
    }
}
