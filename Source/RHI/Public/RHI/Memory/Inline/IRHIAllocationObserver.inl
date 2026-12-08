/**
 * @file IRHIAllocationObserver.inl
 * @brief Interface for observing RHI allocation events.
 */

#pragma once

#include <Algo/ForEach.hpp>
#include <RHI/Memory/IRHIAllocationObserver.hpp>

/**
 * Public
 */

/* */

inline void Lumen::RHI::FRHIAllocationObserverRegistry::Register ( IRHIAllocationObserver &InObserver ) noexcept
{
    if ( Algo::AnyOf( Observers, [&InObserver] ( const IRHIAllocationObserver *Observer ) noexcept -> Bool
    {
        return Observer == &InObserver;
    } ) )
    {
        return;
    }
    Observers.push_back( &InObserver );
}

/* */

inline void Lumen::RHI::FRHIAllocationObserverRegistry::Unregister ( IRHIAllocationObserver &InObserver ) noexcept
{
    for ( USize Index = 0U; Index < Observers.size(); ++Index )
    {

        if ( Observers.at( Index ) == &InObserver )
        {
            Observers.erase( Observers.begin() + static_cast<ISize>( Index ) );
            return;
        }
    }
}

/* */

inline void Lumen::RHI::FRHIAllocationObserverRegistry::NotifyCreated ( const FRHIAllocation &InAllocation ) noexcept
{
    Algo::ForEach( Observers, [&InAllocation] ( IRHIAllocationObserver *Observer ) noexcept
    {
        Observer->OnAllocationCreated( InAllocation );
    } );
}

/* */

inline void Lumen::RHI::FRHIAllocationObserverRegistry::NotifyReleased ( const FRHIAllocation &InAllocation ) noexcept
{
    Algo::ForEach( Observers, [&InAllocation] ( IRHIAllocationObserver *Observer ) noexcept
    {
        Observer->OnAllocationReleased( InAllocation );
    } );
}

/* */

inline void Lumen::RHI::FRHIAllocationObserverRegistry::NotifyMoved ( const FRHIAllocation &InBefore,
                                                                      const FRHIAllocation &InAfter ) noexcept
{
    Algo::ForEach( Observers, [&InBefore, &InAfter] ( IRHIAllocationObserver *Observer ) noexcept
    {
        Observer->OnAllocationMoved( InBefore, InAfter );
    } );
}

/* */

inline Lumen::USize Lumen::RHI::FRHIAllocationObserverRegistry::GetCount () const noexcept
{
    return Observers.size();
}

/* */

inline void Lumen::RHI::FRHIAllocationObserverRegistry::Clear () noexcept
{
    Observers.clear();
}

/**
 * Getter
 */

inline Lumen::RHI::FRHIAllocationObserverRegistry &Lumen::RHI::GetRHIAllocationObserverRegistry () noexcept
{
    static FRHIAllocationObserverRegistry Registry;
    return Registry;
}
