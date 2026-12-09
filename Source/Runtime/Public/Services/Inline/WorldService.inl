/**
 * @file WorldService.inl
 * @brief Template forwarding of the spatial spawn recipe on world owners and handles.
 */

#pragma once

#include <Logging/Logger.hpp>
#include <Meta/Reflection.hpp>

#include <Services/WorldService.hpp>

/**
 * Public
 */

/**
 * FWorldHandle
 */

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
     *       reentrant owner reset must not destroy the world mid-forward.
     */
    const TSharedPtr<Runtime::Internal::FWorldLease> RetainedLease = GetLease();
    FWorld *const World                                            = Get();
    if ( World == nullptr ) [[unlikely]]
    {
        return MakeUnexpected( EActorSpawnError::WorldClosed );
    }
    return World->TrySpawnSpatialActor<ActorType>( InInitialTransform, std::forward<Args>( InArgs )... );
}

/**
 * FWorldOwner
 */

template <typename ActorType, typename... Args>
Lumen::TExpected<Lumen::TSharedRef<ActorType>, Lumen::EActorSpawnError>
Lumen::FWorldOwner::TrySpawnSpatialActor ( const Maths::FMat4x4f &InInitialTransform, Args &&...InArgs ) noexcept
{
    return FWorldHandle( Lease ).TrySpawnSpatialActor<ActorType>( InInitialTransform, std::forward<Args>( InArgs )... );
}

/* */

template <typename TActorType, typename... Args>
Lumen::TExpected<Lumen::TActorRef<TActorType>, Lumen::EActorSpawnError> Lumen::FWorldOwner::Spawn ( const FSpawnDesc &InDesc,
                                                                                                    Args &&...InArgs ) noexcept
{
    if ( not IsValid() ) [[unlikely]]
    {
        return MakeUnexpected( EActorSpawnError::WorldClosed );
    }

    /**
     * INFO: Retain the lease for the call duration: the spawn runs the actor's OnSpawn, and a reentrant
     *       owner reset must not destroy the world mid-forward (same contract as TrySpawnSpatialActor).
     */
    const TSharedPtr<Runtime::Internal::FWorldLease> RetainedLease = Lease;
    FWorld *const World                                            = Get();
    if ( World == nullptr ) [[unlikely]]
    {
        return MakeUnexpected( EActorSpawnError::WorldClosed );
    }
    LUMEN_ASSERT( not World->IsInParallelPhase() );

    /**
     * INFO: Descriptor validation runs before any mutation. A mesh needs a spatial actor (its proxy
     *       transform comes from the spatial registry) and a live geometry lease. The capacity check
     *       is a pre-check, not a reservation: a reentrant attach during OnSpawn can still take the
     *       last slot, in which case the rollback below is the guarantee.
     */
    constexpr Bool bSpatial = Concepts::CSpatialActor<TActorType>;
    if constexpr ( not bSpatial )
    {
        const Bool bHasMesh      = InDesc.Mesh.HasValue();
        const Bool bHasTransform = not( InDesc.Transform == Maths::FMat4x4f::Identity() );
        if ( bHasMesh or bHasTransform ) [[unlikely]]
        {
            return MakeUnexpected( EActorSpawnError::InvalidSpawnDesc );
        }
    }
    if constexpr ( bSpatial )
    {
        Bool bFinite = true;
        for ( UInt32 ColumnIndex = 0U; ColumnIndex < 4U; ++ColumnIndex )
        {
            for ( UInt32 ElementIndex = 0U; ElementIndex < 4U; ++ElementIndex )
            {
                bFinite = bFinite and Maths::IsFinite( InDesc.Transform[ColumnIndex].Data[ElementIndex] );
            }
        }
        if ( not bFinite ) [[unlikely]]
        {
            return MakeUnexpected( EActorSpawnError::InvalidSpawnDesc );
        }
    }
    if ( InDesc.Mesh )
    {
        if ( not InDesc.Mesh->Geometry.IsValid() ) [[unlikely]]
        {
            return MakeUnexpected( EActorSpawnError::InvalidSpawnDesc );
        }
        if ( World->GetAttachedMeshCount() >= World->GetMeshAttachmentCapacity() ) [[unlikely]]
        {
            return MakeUnexpected( EActorSpawnError::MeshCapacityExceeded );
        }
    }

    TActorRef<TActorType> Ref;
    if constexpr ( bSpatial )
    {
        LUMEN_EXPECT( Spawned, World->TrySpawnSpatialActor<TActorType>( InDesc.Transform, std::forward<Args>( InArgs )... ) );
        Ref = TActorRef<TActorType>{ FWorldHandle{ RetainedLease }, Spawned->GetId() };
    }
    else
    {
        LUMEN_EXPECT( Spawned, World->TrySpawnActor<TActorType>( std::forward<Args>( InArgs )... ) );
        Ref = TActorRef<TActorType>{ FWorldHandle{ RetainedLease }, Spawned->GetId() };
    }

    if ( InDesc.Mesh )
    {
        const TExpected<void, EWorldRenderContentError> Attached = AttachMeshInternal( RetainedLease, Ref.GetId(), *InDesc.Mesh );
        if ( not Attached ) [[unlikely]]
        {
            /**
             * INFO: Roll the spawn back so no actor survives unattached. The destroy can itself be
             *       refused (partition journal pressure): the refusal is logged terminally and the
             *       destroy is queued on the lease for the tick-end purge instead of leaking the actor.
             */
            if ( const TExpected<void, EActorDestroyError> Destroyed = World->TryDestroyActor( Ref.GetId() ); not Destroyed )
            {
                LUMEN_LOG_ERROR( LogActor,
                                 "Spawn of actor {} rolled back incompletely: destroy refused (error {}), "
                                 "attach error was {}.",
                                 Ref.GetId(), Lumen::Meta::EnumName( Destroyed.Error() ),
                                 Lumen::Meta::EnumName( Attached.Error() ) );
                RecordPendingDestroyInternal( RetainedLease, Ref.GetId() );
            }
            return MakeUnexpected( ConvertError( Internal::TErrorTag<EActorSpawnError>{}, Attached.Error() ) );
        }
    }
    return Ref;
}

/**
 * TActorRef
 */

template <typename TActorType>
Lumen::TActorRef<TActorType>::TActorRef ( FWorldHandle InWorld, const ActorID InId ) noexcept
    : World( std::move( InWorld ) ), Id( InId )
{
    /* */
}

/* */

template <typename TActorType>
template <Lumen::Concepts::CActorMessage TMessage>
    requires Lumen::Concepts::CMessageListed<TActorType, TMessage>
Lumen::TExpected<void, Lumen::EWorldPostError> Lumen::TActorRef<TActorType>::Post ( const TMessage &InMessage ) const noexcept
{
    return World.Post( Id, FMessage::Make<TMessage>( InvalidActorID, InMessage ) );
}

/* */

template <typename TActorType>
template <Lumen::Concepts::CActorMessage TMessage>
    requires Lumen::Concepts::CMessageListed<TActorType, TMessage>
void Lumen::TActorRef<TActorType>::Tell ( const TMessage &InMessage ) const noexcept
{
    if ( const TExpected<void, EWorldPostError> Result = Post<TMessage>( InMessage ); not Result ) [[unlikely]]
    {
        LUMEN_LOG_ERROR( LogActor, "TActorRef::Tell to actor {} (type {}) rejected (error {}).", Id,
                         Internal::TActorTypeRegistry<TActorType>::ID, Lumen::Meta::EnumName( Result.Error() ) );
    }
}

/* */

template <typename TActorType> Lumen::Bool Lumen::TActorRef<TActorType>::IsValid () const noexcept
{
    return World.IsValid() and Id != InvalidActorID;
}

/* */

template <typename TActorType> Lumen::ActorID Lumen::TActorRef<TActorType>::GetId () const noexcept
{
    return Id;
}

/* */

template <typename TActorType> Lumen::UInt64 Lumen::TActorRef<TActorType>::GetWorldId () const noexcept
{
    /**
     * INFO: Single capture, single test: Get() already gates on IsValid, and re-testing here
     *       would open a TOCTOU window against a concurrent RequestClose.
     */
    FWorld *const WorldPtr = World.Get();
    return WorldPtr ? WorldPtr->GetWorldId() : 0ULL;
}

/* */

template <typename TActorType> Lumen::TActorRef<TActorType>::operator Bool () const noexcept
{
    return IsValid();
}
