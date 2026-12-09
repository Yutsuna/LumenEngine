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
Lumen::TExpected<Lumen::TActorRef<TActorType>, Lumen::EActorSpawnError> Lumen::FWorldOwner::Spawn ( Args &&...InArgs ) noexcept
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

    if constexpr ( Concepts::CSpatialActor<TActorType> )
    {
        LUMEN_EXPECT( Spawned,
                      World->TrySpawnSpatialActor<TActorType>( Maths::FMat4x4f::Identity(), std::forward<Args>( InArgs )... ) );

        return TActorRef<TActorType>{ FWorldHandle{ RetainedLease }, Spawned->GetId() };
    }
    else
    {
        LUMEN_EXPECT( Spawned, World->TrySpawnActor<TActorType>( std::forward<Args>( InArgs )... ) );

        return TActorRef<TActorType>{ FWorldHandle{ RetainedLease }, Spawned->GetId() };
    }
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
