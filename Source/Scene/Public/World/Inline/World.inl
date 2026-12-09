/**
 * @file World.inl
 * @brief Template implementation of the FWorld class.
 */

#pragma once

#include <Actor/ActorRegistry.hpp>
#include <Actor/ActorTypes.hpp>

#include <World/World.hpp>

#include <Concepts/ConstructibleFrom.hpp>
#include <Logging/Logger.hpp>
#include <Meta/Reflection.hpp>

#include <exception>

[[noreturn]] inline void Lumen::Internal::TerminateOnSpawnFailure ( const EActorSpawnError InError ) noexcept
{
    LUMEN_LOG_FATAL( LogActor, "Legacy actor spawn failed with error {}.", Lumen::Meta::EnumName( InError ) );
    std::terminate();
}

template <typename ActorType, typename... Args> Lumen::TSharedRef<ActorType> Lumen::FWorld::SpawnActor ( Args &&...InArgs )
{
    TExpected<TSharedRef<ActorType>, EActorSpawnError> Result = TrySpawnActor<ActorType>( std::forward<Args>( InArgs )... );
    if ( not Result ) [[unlikely]]
    {
        Internal::TerminateOnSpawnFailure( Result.Error() );
    }
    return std::move( *Result );
}

template <typename ActorType, typename... Args>
Lumen::TSharedRef<ActorType> Lumen::FWorld::MakeActorForSpawn ( const FActorContext &InContext, Args &&...InArgs )
{
    /**
     * INFO: Spatial actors receive the world-built context (identity + spatial registry); legacy actors keep
     *       their historical (ActorID, Args...) construction. The check is on the decayed call, so an actor with
     *       a (FActorContext, ExtraArgs...) constructor is detected without touching the legacy ones.
     */
    if constexpr ( Concepts::CConstructibleFrom<ActorType, const FActorContext &, Args...> )
    {
        return MakeShared<ActorType>( InContext, std::forward<Args>( InArgs )... );
    }
    else
    {
        return MakeShared<ActorType>( InContext.Id, std::forward<Args>( InArgs )... );
    }
}

template <typename ActorType, typename... Args>
Lumen::TExpected<Lumen::TSharedRef<ActorType>, Lumen::EActorSpawnError>
Lumen::FWorld::SpawnActorCore ( const Bool bActivateImmediately, Args &&...InArgs ) noexcept
{
    if ( bShuttingDown )
    {
        return MakeUnexpected( EActorSpawnError::WorldClosed );
    }

    TExpected<ActorID, EActorSpawnError> AllocatedId = Internal::FActorRegistry::AllocateId();
    if ( not AllocatedId ) [[unlikely]]
    {
        return MakeUnexpected( AllocatedId.Error() );
    }
    const ActorID NewId = *AllocatedId;

    TSharedRef<ActorType> NewActor =
        MakeActorForSpawn<ActorType>( FActorContext{ NewId, Registry }, std::forward<Args>( InArgs )... );
    if ( not NewActor->bRegistered ) [[unlikely]]
    {
        Internal::FActorRegistry::ReleaseId( NewId );
        return MakeUnexpected( EActorSpawnError::RegistrationFailed );
    }

    NewActor->ReserveOutbox( Desc.ActorOutboxCapacity );
    TSharedPtr<AActor> StoredActor             = NewActor;
    TExpected<void, EActorSpawnError> Inserted = InsertActorOnly( StoredActor );
    if ( not Inserted )
    {
        return MakeUnexpected( Inserted.Error() );
    }
    if ( bActivateImmediately )
    {
        ActivateActor( StoredActor );
    }
    return NewActor;
}

template <typename ActorType, typename... Args>
Lumen::TExpected<Lumen::TSharedRef<ActorType>, Lumen::EActorSpawnError> Lumen::FWorld::TrySpawnActor ( Args &&...InArgs ) noexcept
{
    return SpawnActorCore<ActorType>( true, std::forward<Args>( InArgs )... );
}

template <typename ActorType, typename... Args>
Lumen::TExpected<Lumen::TSharedRef<ActorType>, Lumen::EActorSpawnError>
Lumen::FWorld::TrySpawnSpatialActor ( const Maths::FMat4x4f &InInitialTransform, Args &&...InArgs ) noexcept
{
    LUMEN_ASSERT( not bInParallelPhase );

    /**
     * INFO: Atomic spatial spawn order: construct with context, insert into the world, register spatially,
     *       commit the initial transform, and only then activate — OnSpawn may SetTransform/Emit against a
     *       fully registered actor. Every failure after insertion rolls the whole spawn back.
     */
    LUMEN_EXPECT( Spawned, SpawnActorCore<ActorType>( false, std::forward<Args>( InArgs )... ) );
    const TSharedPtr<AActor> StoredActor = Spawned;

    const TExpected<void, ESpatialRegistryError> Registered = Registry.TryRegisterSpatialEntity( Spawned->GetId() );
    if ( not Registered ) [[unlikely]]
    {
        TeardownActor( StoredActor );
        return MakeUnexpected( EActorSpawnError::SpatialRegistrationFailed );
    }

    Registry.UpdateTransform( Spawned->GetId(), InInitialTransform );
    ActivateActor( StoredActor );

    /**
     * INFO: An activation that leaves the actor non-Active (self-retired in OnSpawn, or a derived hook that
     *       skipped the base) must not survive the spawn: tear it down completely, spatial registration included.
     */
    if ( Spawned->GetLifecycle() != EActorLifecycle::Active ) [[unlikely]]
    {
        TeardownActor( StoredActor );
        return MakeUnexpected( EActorSpawnError::SpatialRegistrationFailed );
    }

    return Spawned;
}

template <typename ActorType, typename... Args> Lumen::FActorRef Lumen::FWorld::SpawnActorDeferred ( Args &&...InArgs )
{
    TExpected<FActorRef, EActorSpawnError> Result = TrySpawnActorDeferred<ActorType>( std::forward<Args>( InArgs )... );
    if ( not Result ) [[unlikely]]
    {
        Internal::TerminateOnSpawnFailure( Result.Error() );
    }
    return *Result;
}

template <typename ActorType, typename... Args>
Lumen::TExpected<Lumen::FActorRef, Lumen::EActorSpawnError> Lumen::FWorld::TrySpawnActorDeferred ( Args &&...InArgs ) noexcept
{
    if ( bShuttingDown )
    {
        return MakeUnexpected( EActorSpawnError::WorldClosed );
    }

    TExpected<ActorID, EActorSpawnError> AllocatedId = Internal::FActorRegistry::AllocateId();
    if ( not AllocatedId ) [[unlikely]]
    {
        return MakeUnexpected( AllocatedId.Error() );
    }
    const ActorID NewId = *AllocatedId;

    TSharedRef<ActorType> NewActor =
        MakeActorForSpawn<ActorType>( FActorContext{ NewId, Registry }, std::forward<Args>( InArgs )... );
    if ( not NewActor->bRegistered ) [[unlikely]]
    {
        Internal::FActorRegistry::ReleaseId( NewId );
        return MakeUnexpected( EActorSpawnError::RegistrationFailed );
    }

    NewActor->ReserveOutbox( Desc.ActorOutboxCapacity );
    NewActor->SuspendRouting();

    TSharedPtr<AActor> StoredActor = NewActor;
    if ( not QueueDeferredCommand( NewId, FDeferredSpawnCommand{ .Actor = StoredActor } ) ) [[unlikely]]
    {
        return MakeUnexpected( EActorSpawnError::DeferredQueueFull );
    }
    return FActorRef( NewId );
}
