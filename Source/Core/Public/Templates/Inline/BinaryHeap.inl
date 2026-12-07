/**
 * @file BinaryHeap.inl
 * @brief Inline implementation of the TBinaryHeap container.
 */

#pragma once

#include <Templates/BinaryHeap.hpp>
#include <Templates/Invoke.hpp>

#include <utility>

/**
 * Public
 */

template <typename TValue, typename TCompare>
Lumen::TBinaryHeap<TValue, TCompare>::TBinaryHeap ( const USize InCapacity ) noexcept
{
    Data.reserve( InCapacity );
}

/* */

template <typename TValue, typename TCompare>
Lumen::TBinaryHeap<TValue, TCompare>::TBinaryHeap ( TCompare InCompare ) noexcept : Compare( std::move( InCompare ) )
{
    /* */
}

/* */

template <typename TValue, typename TCompare> void Lumen::TBinaryHeap<TValue, TCompare>::Push ( TValue InValue ) noexcept
{
    Data.push_back( std::move( InValue ) );
    TValue Value = std::move( Data.back() );
    SiftUp( Data.size() - 1U, std::move( Value ) );
}

/* */

template <typename TValue, typename TCompare> TValue Lumen::TBinaryHeap<TValue, TCompare>::Pop () noexcept
{
    LUMEN_ASSERT( not IsEmpty() );

    TValue Result = std::move( Data.front() );
    TValue Value  = std::move( Data.back() );
    Data.pop_back();
    if ( not Data.empty() )
    {
        SiftDown( 0U, std::move( Value ) );
    }
    return Result;
}

/* */

template <typename TValue, typename TCompare>
void Lumen::TBinaryHeap<TValue, TCompare>::Reserve ( const USize InCapacity ) noexcept
{
    Data.reserve( InCapacity );
}

/* */

template <typename TValue, typename TCompare> void Lumen::TBinaryHeap<TValue, TCompare>::Clear () noexcept
{
    Data.clear();
}

/* */

template <typename TValue, typename TCompare> Lumen::TOptional<TValue> Lumen::TBinaryHeap<TValue, TCompare>::TryPop () noexcept
{
    if ( IsEmpty() )
    {
        return {};
    }
    return TOptional<TValue>( Pop() );
}

/* */

template <typename TValue, typename TCompare> const TValue &Lumen::TBinaryHeap<TValue, TCompare>::Top () const noexcept
{
    LUMEN_ASSERT( not IsEmpty() );
    return Data.front();
}

/* */

template <typename TValue, typename TCompare>
Lumen::TOptional<const TValue *> Lumen::TBinaryHeap<TValue, TCompare>::TryTop () const noexcept
{
    if ( IsEmpty() )
    {
        return {};
    }
    return TOptional<const TValue *>( &Data.front() );
}

/* */

template <typename TValue, typename TCompare> Lumen::Bool Lumen::TBinaryHeap<TValue, TCompare>::IsEmpty () const noexcept
{
    return Data.empty();
}

/* */

template <typename TValue, typename TCompare> Lumen::USize Lumen::TBinaryHeap<TValue, TCompare>::GetSize () const noexcept
{
    return Data.size();
}
/* */

template <typename TValue, typename TCompare> Lumen::USize Lumen::TBinaryHeap<TValue, TCompare>::GetCapacity () const noexcept
{
    return Data.capacity();
}

/**
 * Private
 */

template <typename TValue, typename TCompare>
void Lumen::TBinaryHeap<TValue, TCompare>::SiftUp ( USize InHole, TValue &&InValue ) noexcept
{
    /**
     * INFO: Climb while InValue outranks the parent, shifting ancestors down into the hole.
     */

    while ( InHole > 0U )
    {
        const USize ParentIndex = ( InHole - 1U ) / 2U;
        if ( not Invoke( Compare, InValue, Data[ParentIndex] ) )
        {
            break;
        }
        Data[InHole] = std::move( Data[ParentIndex] );
        InHole       = ParentIndex;
    }

    Data[InHole] = std::move( InValue );
}

/* */

template <typename TValue, typename TCompare>
void Lumen::TBinaryHeap<TValue, TCompare>::SiftDown ( USize InHole, TValue &&InValue ) noexcept
{
    const USize Count = Data.size();

    /**
     * INFO: Descend towards the highest-priority child while it outranks InValue.
     */
    while ( true )
    {
        const USize LeftChild = ( 2U * InHole ) + 1U;
        if ( LeftChild >= Count )
        {
            break;
        }

        const USize RightChild = LeftChild + 1U;
        const USize Child = RightChild < Count and Invoke( Compare, Data[RightChild], Data[LeftChild] ) ? RightChild : LeftChild;

        if ( not Invoke( Compare, Data[Child], InValue ) )
        {
            break;
        }

        Data[InHole] = std::move( Data[Child] );
        InHole       = Child;
    }
    Data[InHole] = std::move( InValue );
}
