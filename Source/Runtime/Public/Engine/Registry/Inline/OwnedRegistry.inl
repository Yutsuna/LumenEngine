/**
 * @file OwnedRegistry.inl
 * @brief Owner bookkeeping and dispatch-safe removal of TOwnedRegistry.
 */

#pragma once

#include <Engine/Registry/OwnedRegistry.hpp>

#include <Algo/Any.hpp>
#include <Algo/ForEach.hpp>
#include <String/StringUtils.hpp>
#include <Templates/Unexpected.hpp>

#include <utility>

/**
 * Public
 */

template <typename TEntry>
Lumen::Runtime::TOwnedRegistry<TEntry>::FDispatchScope::FDispatchScope ( TOwnedRegistry &InRegistry ) noexcept
    : Registry( InRegistry )
{
    ++Registry.DispatchDepth;
}

/* */

template <typename TEntry> Lumen::Runtime::TOwnedRegistry<TEntry>::FDispatchScope::~FDispatchScope () noexcept
{
    --Registry.DispatchDepth;
    Registry.Purge();
}

/* */

template <typename TEntry>
template <typename TEquivalent>
Lumen::TExpected<Lumen::Runtime::TOwnedRegistration<TEntry>, Lumen::Runtime::FOwnedCollision>
Lumen::Runtime::TOwnedRegistry<TEntry>::Register ( const FStringView InName,
                                                   const FStringView InOwner,
                                                   TEntry &&InEntry,
                                                   TEquivalent &&InIsEquivalent ) noexcept
{
    if ( FSlot *const Slot = FindSlot( InName ) )
    {
        if ( not InIsEquivalent( FStringView( Slot->Name ), std::as_const( Slot->Entry ), std::as_const( InEntry ) ) )
            [[unlikely]]
        {
            return MakeUnexpected( FOwnedCollision{ .Name = Slot->Name, .Owner = Slot->Owners.front() } );
        }
        if ( not Algo::AnyOf( Slot->Owners, [InOwner] ( const FString &InHolder ) noexcept -> Bool
        {
            return InHolder == InOwner;
        } ) )
        {
            Slot->Owners.emplace_back( InOwner );
        }
        return TOwnedRegistration<TEntry>{ .Entry = &Slot->Entry, .bCreated = false };
    }

    Slots.push_back( MakeUnique<FSlot>(
        FSlot{ .Name = FString( InName ), .Owners = { FString( InOwner ) }, .Entry = std::move( InEntry ) } ) );
    return TOwnedRegistration<TEntry>{ .Entry = &Slots.back()->Entry, .bCreated = true };
}

/* */

template <typename TEntry>
template <typename TOnRemoved>
void Lumen::Runtime::TOwnedRegistry<TEntry>::ReleaseOwner ( const FStringView InOwner, TOnRemoved &&InOnRemoved ) noexcept
{
    ForEachSlot( [InOwner, &InOnRemoved] ( FSlot &InOutSlot ) noexcept
    {
        if ( std::erase( InOutSlot.Owners, InOwner ) > 0ULL and InOutSlot.Owners.empty() )
        {
            InOnRemoved( FStringView( InOutSlot.Name ), InOutSlot.Entry );
        }
    } );
}

/* */

template <typename TEntry> void Lumen::Runtime::TOwnedRegistry<TEntry>::ReleaseOwner ( const FStringView InOwner ) noexcept
{
    ReleaseOwner( InOwner, [] ( const FStringView, TEntry & ) noexcept
    {
        /* */
    } );
}

/* */

template <typename TEntry> TEntry *Lumen::Runtime::TOwnedRegistry<TEntry>::Find ( const FStringView InName ) noexcept
{
    FSlot *const Slot = FindSlot( InName );
    return Slot != nullptr ? &Slot->Entry : nullptr;
}

/* */

template <typename TEntry>
template <typename TCallback>
void Lumen::Runtime::TOwnedRegistry<TEntry>::ForEach ( TCallback &&InCallback ) noexcept
{
    ForEachSlot( [&InCallback] ( FSlot &InOutSlot ) noexcept
    {
        InCallback( FStringView( InOutSlot.Name ), InOutSlot.Entry );
    } );
}

/* */

template <typename TEntry> void Lumen::Runtime::TOwnedRegistry<TEntry>::Clear () noexcept
{
    Algo::ForEach( Slots, [] ( TUniquePtr<FSlot> &InOutSlot ) noexcept
    {
        InOutSlot->Owners.clear();
    } );
    Purge();
}

/* */

template <typename TEntry>
typename Lumen::Runtime::TOwnedRegistry<TEntry>::FDispatchScope Lumen::Runtime::TOwnedRegistry<TEntry>::BeginDispatch () noexcept
{
    return FDispatchScope( *this );
}

/**
 * Private
 */

template <typename TEntry>
typename Lumen::Runtime::TOwnedRegistry<TEntry>::FSlot *
Lumen::Runtime::TOwnedRegistry<TEntry>::FindSlot ( const FStringView InName ) noexcept
{
    TUniquePtr<FSlot> *const Found = Algo::ForEachUntil( Slots, [InName] ( const TUniquePtr<FSlot> &InSlot ) noexcept -> Bool
    {
        return not InSlot->Owners.empty() and EqualsIgnoreCase( InSlot->Name, InName );
    } );
    return Found != nullptr ? Found->Get() : nullptr;
}

/* */

template <typename TEntry>
template <typename TVisitor>
void Lumen::Runtime::TOwnedRegistry<TEntry>::ForEachSlot ( TVisitor &&InVisitor ) noexcept
{
    /**
     * INFO: Indexed with a fixed bound: the visitor may register (reallocating Slots) or release
     *       (tombstoning under this scope) while the walk is running.
     */
    const FDispatchScope Scope = BeginDispatch();
    const USize Count          = Slots.size();
    for ( USize Index = 0ULL; Index < Count; ++Index )
    {
        FSlot &Slot = *Slots[Index];
        if ( not Slot.Owners.empty() )
        {
            InVisitor( Slot );
        }
    }
}

/* */

template <typename TEntry> void Lumen::Runtime::TOwnedRegistry<TEntry>::Purge () noexcept
{
    if ( DispatchDepth == 0U )
    {
        std::erase_if( Slots, [] ( const TUniquePtr<FSlot> &InSlot ) noexcept -> Bool
        {
            return InSlot->Owners.empty();
        } );
    }
}
