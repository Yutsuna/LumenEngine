/**
 * @file WorldServiceTestAccess.inl
 * @brief Internal world inspection hooks.
 */

#pragma once

#include <Services/WorldServiceTestAccess.hpp>

inline Lumen::FWorld *Lumen::Runtime::Internal::FWorldServiceTestAccess::GetWorld ( const FWorldHandle &InHandle ) noexcept
{
    const TSharedPtr<FWorldLease> &Lease = InHandle.GetLease();
    return Lease.IsValid() ? &Lease->World : nullptr;
}

/* */

inline Lumen::FWorld *Lumen::Runtime::Internal::FWorldServiceTestAccess::GetWorld ( const FWorldOwner &InOwner ) noexcept
{
    return GetWorld( FWorldHandle( InOwner ) );
}

/* */

inline Lumen::FWorldIngressJournal *
Lumen::Runtime::Internal::FWorldServiceTestAccess::GetJournal ( const FWorldHandle &InHandle ) noexcept
{
    return InHandle.IsValid() ? &InHandle.GetLease()->Journal : nullptr;
}

/* */

inline Lumen::FWorldIngressJournal *
Lumen::Runtime::Internal::FWorldServiceTestAccess::GetJournal ( const FWorldOwner &InOwner ) noexcept
{
    return GetJournal( FWorldHandle( InOwner ) );
}
