/**
 * @file ActorTypes.cpp
 * @brief Implementation of actor types.
 */

#include <Actor/Actor.hpp>
#include <Actor/ActorRegistry.hpp>

/**
 * Public
 */

const Lumen::FLogCategory Lumen::LogActor( "Actor" );

/* */

Lumen::FActorRef::FActorRef ( FActorId InId ) noexcept : Id( InId )
{
    /* */
}

/* */

Lumen::FActorRef::FActorRef ( AActor *InActor ) noexcept : Id( InActor != nullptr ? InActor->GetId() : 0ULL )
{
    /* */
}

/* */

Lumen::FActorId Lumen::FActorRef::GetId () const noexcept
{
    return Id;
}

/* */

Lumen::Bool Lumen::FActorRef::IsValid () const noexcept
{
    return Id != 0ULL;
}

/* */

Lumen::TExpected<void, Lumen::EActorSendError> Lumen::FActorRef::EnqueueMessage ( const FMessage &InMessage ) const noexcept
{
    return Lumen::Internal::FActorRegistry::EnqueueMessage( Id, InMessage );
}
