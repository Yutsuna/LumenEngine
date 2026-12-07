/**
 * @file SlotStorage.inl
 * @brief Inline implementation of the TSlotStorage container.
 */

#pragma once

#include <Memory/SlotStorage.hpp>

#include <utility>

/**
 * Public
 */

template <typename TValue, typename THandle>
Lumen::TSlotStorage<TValue, THandle>::TSlotStorage ( const USize InCapacity ) noexcept
{
    Slots.reserve( InCapacity );
}

/* */

template <typename TValue, typename THandle>
template <typename... ArgumentTypes>
THandle Lumen::TSlotStorage<TValue, THandle>::Emplace ( ArgumentTypes &&...InArguments ) noexcept
{
    const UInt32 Index = FreeHead != InvalidSlotIndex ? FreeHead : static_cast<UInt32>( Slots.size() );
    if ( FreeHead != InvalidSlotIndex )
    {
        FreeHead = Slots[Index].NextFree;
    }
    else
    {
        Slots.push_back( FSlot{} );
    }
    Slots[Index].Value.Emplace( std::forward<ArgumentTypes>( InArguments )... );
    ++AliveCount;
    return THandle{ Index, Slots[Index].Generation };
}

/* */

template <typename TValue, typename THandle> THandle Lumen::TSlotStorage<TValue, THandle>::Acquire ( TValue InValue ) noexcept
{
    return Emplace( std::move( InValue ) );
}

/* */

template <typename TValue, typename THandle>
Lumen::Bool Lumen::TSlotStorage<TValue, THandle>::Release ( const THandle InHandle ) noexcept
{
    FSlot *const Slot = FindSlot( InHandle );
    if ( Slot == nullptr )
    {
        return false;
    }
    Slot->Value.Reset();
    Slot->Generation = NextGeneration( Slot->Generation );
    Slot->NextFree   = FreeHead;
    FreeHead         = InHandle.Index;
    --AliveCount;
    return true;
}

/* */

template <typename TValue, typename THandle>
Lumen::TOptional<TValue *> Lumen::TSlotStorage<TValue, THandle>::Get ( const THandle InHandle ) noexcept
{
    FSlot *const Slot = FindSlot( InHandle );
    return Slot != nullptr ? TOptional<TValue *>( &*Slot->Value ) : TOptional<TValue *>{};
}

/* */

template <typename TValue, typename THandle>
Lumen::TOptional<const TValue *> Lumen::TSlotStorage<TValue, THandle>::Get ( const THandle InHandle ) const noexcept
{
    const FSlot *const Slot = FindSlot( InHandle );
    return Slot != nullptr ? TOptional<const TValue *>( &*Slot->Value ) : TOptional<const TValue *>{};
}

/* */

template <typename TValue, typename THandle>
Lumen::Bool Lumen::TSlotStorage<TValue, THandle>::Contains ( const THandle InHandle ) const noexcept
{
    return FindSlot( InHandle ) != nullptr;
}

/* */

template <typename TValue, typename THandle> Lumen::Bool Lumen::TSlotStorage<TValue, THandle>::IsEmpty () const noexcept
{
    return AliveCount == 0ULL;
}

/* */

template <typename TValue, typename THandle> Lumen::USize Lumen::TSlotStorage<TValue, THandle>::GetSize () const noexcept
{
    return AliveCount;
}

/* */

template <typename TValue, typename THandle> Lumen::USize Lumen::TSlotStorage<TValue, THandle>::GetSlotCount () const noexcept
{
    return Slots.size();
}

/* */

template <typename TValue, typename THandle> Lumen::USize Lumen::TSlotStorage<TValue, THandle>::GetCapacity () const noexcept
{
    return Slots.capacity();
}

/* */

template <typename TValue, typename THandle>
void Lumen::TSlotStorage<TValue, THandle>::Reserve ( const USize InCapacity ) noexcept
{
    Slots.reserve( InCapacity );
}

/* */

template <typename TValue, typename THandle> void Lumen::TSlotStorage<TValue, THandle>::Clear () noexcept
{
    for ( FSlot &Slot : Slots )
    {
        Slot.Value.Reset();
        Slot.Generation = NextGeneration( Slot.Generation );
    }
    const USize Count = Slots.size();
    FreeHead          = Count > 0ULL ? 0U : InvalidSlotIndex;
    for ( USize Index = 0ULL; Index + 1ULL < Count; ++Index )
    {
        Slots[Index].NextFree = static_cast<UInt32>( Index + 1ULL );
    }
    if ( Count > 0ULL )
    {
        Slots[Count - 1ULL].NextFree = InvalidSlotIndex;
    }
    AliveCount = 0ULL;
}

/* */

template <typename TValue, typename THandle>
template <typename TFunc>
void Lumen::TSlotStorage<TValue, THandle>::ForEachAlive ( TFunc &&InFunc ) noexcept
{
    for ( USize Index = 0ULL; Index < Slots.size(); ++Index )
    {
        FSlot &Slot = Slots[Index];
        if ( Slot.Value )
        {
            InFunc( THandle{ static_cast<UInt32>( Index ), Slot.Generation }, *Slot.Value );
        }
    }
}

/* */

template <typename TValue, typename THandle>
template <typename TFunc>
void Lumen::TSlotStorage<TValue, THandle>::ForEachAlive ( TFunc &&InFunc ) const noexcept
{
    for ( USize Index = 0ULL; Index < Slots.size(); ++Index )
    {
        const FSlot &Slot = Slots[Index];
        if ( Slot.Value )
        {
            InFunc( THandle{ static_cast<UInt32>( Index ), Slot.Generation }, *Slot.Value );
        }
    }
}

/**
 * Private
 */

template <typename TValue, typename THandle>
Lumen::TSlotStorage<TValue, THandle>::FSlot *Lumen::TSlotStorage<TValue, THandle>::FindSlot ( const THandle InHandle ) noexcept
{
    if ( InHandle.Index == InvalidSlotIndex or InHandle.Generation == 0U or InHandle.Index >= Slots.size() )
    {
        return nullptr;
    }
    FSlot &Slot = Slots[InHandle.Index];
    return Slot.Value and Slot.Generation == InHandle.Generation ? &Slot : nullptr;
}

/* */

template <typename TValue, typename THandle>
const Lumen::TSlotStorage<TValue, THandle>::FSlot *
Lumen::TSlotStorage<TValue, THandle>::FindSlot ( const THandle InHandle ) const noexcept
{
    if ( InHandle.Index == InvalidSlotIndex or InHandle.Generation == 0U or InHandle.Index >= Slots.size() )
    {
        return nullptr;
    }
    const FSlot &Slot = Slots[InHandle.Index];
    return Slot.Value and Slot.Generation == InHandle.Generation ? &Slot : nullptr;
}
