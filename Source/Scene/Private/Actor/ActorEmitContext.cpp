/**
 * @file ActorEmitContext.cpp
 * @brief Per-actor bounded outbox implementation.
 */

#include <Actor/ActorEmitContext.hpp>

/**
 * Public
 */

void Lumen::FActorEmitContext::Reserve ( const USize InCapacity )
{
    Emissions.reserve( InCapacity );
    PendingEvents.reserve( InCapacity );
    ReservedCapacity = InCapacity;
}

/* */

Lumen::TExpected<void, Lumen::EActorSendError> Lumen::FActorEmitContext::Emit ( const FActorId InTarget,
                                                                                const FMessage &InMessage ) noexcept
{
    if ( InTarget == InvalidActorId )
    {
        return MakeUnexpected( EActorSendError::InvalidActor );
    }

    if ( Emissions.size() >= ReservedCapacity ) [[unlikely]]
    {
        return MakeUnexpected( EActorSendError::OutboxFull );
    }

    FActorEmission Emission{ .Target = InTarget, .Sender = Sender, .SenderSequence = NextSenderSequence, .Message = InMessage };
    Emission.Message.Sender = Sender;
    ++NextSenderSequence;
    Emissions.push_back( Emission );
    return {};
}

/* */

Lumen::TSpan<const Lumen::FActorEmission> Lumen::FActorEmitContext::GetEmissions () const noexcept
{
    return { Emissions.data(), Emissions.size() };
}

/* */

Lumen::TExpected<void, Lumen::EActorSendError> Lumen::FActorEmitContext::EmitEvent ( const FMessage &InMessage ) noexcept
{
    if ( PendingEvents.size() >= ReservedCapacity ) [[unlikely]]
    {
        return MakeUnexpected( EActorSendError::OutboxFull );
    }

    PendingEvents.push_back( InMessage );

    return {};
}

/* */

Lumen::TSpan<const Lumen::FMessage> Lumen::FActorEmitContext::GetPendingEvents () const noexcept
{
    return { PendingEvents.data(), PendingEvents.size() };
}

/* */

Lumen::UInt64 Lumen::FActorEmitContext::GetFrameIndex () const noexcept
{
    return FrameIndex;
}

/**
 * Private
 */

void Lumen::FActorEmitContext::Begin ( const FActorId InSender, const UInt64 InFrameIndex ) noexcept
{
    /**
     * INFO: PendingEvents intentionally survive Begin().
     *       Events emitted from OnSpawn before any tick must still reach the world drain at the first phase fence.
     *       The world clears them when it drains.
     */

    Emissions.clear();
    Sender              = InSender;
    FrameIndex          = InFrameIndex;
    NextSenderSequence  = 0ULL;
    NextCommandSequence = 0ULL;
}

/* */

Lumen::UInt64 Lumen::FActorEmitContext::AllocateCommandSequence () noexcept
{
    return NextCommandSequence++;
}

/* */

void Lumen::FActorEmitContext::ClearPendingEvents () noexcept
{
    PendingEvents.clear();
}
