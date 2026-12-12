/**
 * @file Triangle.inl
 * @brief Inline implementation of the Triangle template.
 */

#pragma once

#include <Maths/Triangle.hpp>

/**
 * Public
 */

template <typename Type>
    requires Lumen::Concepts::CIsArithmetic<Type>
constexpr Lumen::Bool Lumen::Maths::TTriangle<Type>::operator==( const TTriangle &Other ) const noexcept
{
    return ( Vertices[0] == Other.Vertices[0] ) and ( Vertices[1] == Other.Vertices[1] ) and ( Vertices[2] == Other.Vertices[2] );
}

/* */

template <typename Type>
    requires Lumen::Concepts::CIsArithmetic<Type>
constexpr Lumen::Bool Lumen::Maths::TTriangle<Type>::operator!=( const TTriangle &Other ) const noexcept
{
    return not( *this == Other );
}

/* */

template <typename Type>
    requires Lumen::Concepts::CIsArithmetic<Type>
constexpr Lumen::Maths::TTriangle<Type>::VertexType &Lumen::Maths::TTriangle<Type>::operator[]( const USize Index ) noexcept
{
    LUMEN_ASSERT( Index < 3ULL );
    [[assume( Index < 3ULL )]];
    return Vertices[Index];
}

/* */

template <typename Type>
    requires Lumen::Concepts::CIsArithmetic<Type>
constexpr const Lumen::Maths::TTriangle<Type>::VertexType &
Lumen::Maths::TTriangle<Type>::operator[]( const USize Index ) const noexcept
{
    LUMEN_ASSERT( Index < 3ULL );
    [[assume( Index < 3ULL )]];
    return Vertices[Index];
}

/* */

template <typename Type>
    requires Lumen::Concepts::CIsArithmetic<Type>
constexpr Lumen::Maths::TTriangle<Type>::VertexType Lumen::Maths::TTriangle<Type>::Centroid () const noexcept
{
    const VertexType Sum = Vertices[0] + Vertices[1] + Vertices[2];
    if constexpr ( Lumen::Concepts::CIsFloatingPoint<Type> )
    {
        return Sum * ( Type{ 1 } / Type{ 3 } );
    }
    else
    {
        return Sum / Type{ 3 };
    }
}

/* */

template <typename Type>
    requires Lumen::Concepts::CIsArithmetic<Type>
constexpr Lumen::Maths::TTriangle<Type>::VertexType Lumen::Maths::TTriangle<Type>::FaceNormal () const noexcept
{
    return ( Vertices[1] - Vertices[0] ).Cross( Vertices[2] - Vertices[0] );
}

/* */

template <typename Type>
    requires Lumen::Concepts::CIsArithmetic<Type>
constexpr Lumen::Bool Lumen::Maths::TTriangle<Type>::IsDegenerate () const noexcept
{
    return FaceNormal().LengthSquared() == Type{ 0 };
}

/* */

template <typename Type>
    requires Lumen::Concepts::CIsArithmetic<Type>
constexpr Lumen::Bool Lumen::Maths::TTriangle<Type>::IsFinite () const noexcept
{
    return Vertices[0].IsFinite() and Vertices[1].IsFinite() and Vertices[2].IsFinite();
}

/* */

template <typename Type>
    requires Lumen::Concepts::CIsArithmetic<Type>
constexpr Type Lumen::Maths::TTriangle<Type>::Area () const noexcept
    requires Lumen::Concepts::CIsFloatingPoint<Type>
{
    return FaceNormal().Length() * Type{ 0.5 };
}
