/**
 * @file LaunchWorldModule.cpp
 * @brief World ownership, ingress posting and centralized ticking.
 */

#include <Engine/Modules/LaunchWorldLease.hpp>
#include <Engine/Modules/LaunchWorldModule.hpp>

#include <Logging/Logger.hpp>

#include <utility>

/**
 * Private
 */

namespace
{

LUMEN_LOG_DEFINE_CATEGORY( LogLaunchWorld, "LaunchWorld" );

}

inline Lumen::Launch::Internal::FWorldLease::FWorldLease ( const FWorldDesc &InDesc ) noexcept
    : World( MakeUnique<FWorld>( InDesc ) )
{
    Journal.Reserve( FWorldIngressJournal::DefaultCapacity );
    World->SetIngressJournal( &Journal );
}

/**
 * Public
 */

LUMEN_REGISTER_MODULE( Lumen::Launch::FLaunchWorldModule )

Lumen::Launch::FWorldHandle::FWorldHandle ( TSharedPtr<Internal::FWorldLease> InLease ) noexcept : Lease( std::move( InLease ) )
{
    /* */
}

Lumen::Launch::FWorldHandle::FWorldHandle ( FWorldHandle &&InOther ) noexcept : Lease( std::move( InOther.Lease ) )
{
    /* */
}

Lumen::Launch::FWorldHandle &Lumen::Launch::FWorldHandle::operator=( FWorldHandle &&InOther ) noexcept
{
    if ( this != &InOther )
    {
        Reset();
        Lease = std::move( InOther.Lease );
    }
    return *this;
}

Lumen::Launch::FWorldHandle::~FWorldHandle () noexcept
{
    Reset();
}

void Lumen::Launch::FWorldHandle::Reset () noexcept
{
    if ( Lease.IsValid() and Lease->Owner != nullptr )
    {
        Lease->Owner->ReleaseWorld( *Lease );
    }
    Lease.Reset();
}

Lumen::Bool Lumen::Launch::FWorldHandle::IsValid () const noexcept
{
    return Lease.IsValid() and Lease->Owner != nullptr;
}

Lumen::FWorld *Lumen::Launch::FWorldHandle::Get () const noexcept
{
    return IsValid() ? Lease->World.Get() : nullptr;
}

Lumen::UInt64 Lumen::Launch::FWorldHandle::GetLastCompletedFrame () const noexcept
{
    return Lease.IsValid() ? Lease->LastCompletedFrame : 0ULL;
}

Lumen::FWorldIngressJournal *Lumen::Launch::FWorldHandle::GetJournal () const noexcept
{
    return IsValid() ? &Lease->Journal : nullptr;
}

Lumen::TExpected<void, Lumen::Launch::EWorldPostError> Lumen::Launch::FWorldHandle::Post ( const ActorID InTarget,
                                                                                           const FMessage &InMessage ) noexcept
{
    if ( not IsValid() )
    {
        return MakeUnexpected( EWorldPostError::InvalidHandle );
    }
    const auto Posted = Lease->Journal.AppendMessage( Lease->World->GetFrameIndex() + 1ULL, InTarget, InvalidActorID, InMessage );
    if ( Posted )
    {
        return {};
    }
    return MakeUnexpected( Posted.Error() == EWorldIngressError::CapacityExceeded ? EWorldPostError::CapacityExceeded
                                                                                  : EWorldPostError::FrameOrderViolation );
}

const Lumen::TSharedPtr<Lumen::Launch::Internal::FWorldLease> &Lumen::Launch::FWorldHandle::GetLease () const noexcept
{
    return Lease;
}

Lumen::Launch::FLaunchWorldModule::~FLaunchWorldModule () noexcept
{
    for ( const TSharedPtr<Internal::FWorldLease> &Lease : Worlds )
    {
        Lease->Owner = nullptr;
    }
    Worlds.clear();
}

Lumen::Launch::TLaunchResult<Lumen::Launch::FWorldHandle>
Lumen::Launch::FLaunchWorldModule::CreateWorld ( const FWorldDesc &InDesc ) noexcept
{
    TSharedRef<Internal::FWorldLease> Lease = MakeShared<Internal::FWorldLease>( InDesc );
    Lease->Owner                            = this;
    Worlds.emplace_back( Lease );
    return FWorldHandle( Lease );
}

void Lumen::Launch::FLaunchWorldModule::ReleaseWorld ( Internal::FWorldLease &InLease ) noexcept
{
    for ( USize Index = 0ULL; Index < Worlds.size(); ++Index )
    {
        if ( Worlds[Index].Get() == &InLease )
        {
            Worlds.erase( Worlds.begin() + static_cast<ISize>( Index ) );
            break;
        }
    }
    InLease.Owner = nullptr;
}

void Lumen::Launch::FLaunchWorldModule::Tick ( const Float64 InDeltaSeconds, const Float64 LUMEN_UNUSED InAlpha ) noexcept
{
    LastTickError.Reset();
    for ( const TSharedPtr<Internal::FWorldLease> &Lease : Worlds )
    {
        const auto Ticked = Lease->World->TryTick( InDeltaSeconds );

        if ( not Ticked )
        {
            LastTickError.Emplace( Ticked.Error() );
            LUMEN_LOG_WARNING( LogLaunchWorld, "World tick failed with error {}.", static_cast<UInt32>( Ticked.Error() ) );
            continue;
        }

        Lease->LastCompletedFrame = Ticked->FrameIndex;
        Lease->Journal.Clear();
    }
}

Lumen::TOptional<Lumen::EWorldTickError> Lumen::Launch::FLaunchWorldModule::GetLastTickError () const noexcept
{
    return LastTickError;
}
