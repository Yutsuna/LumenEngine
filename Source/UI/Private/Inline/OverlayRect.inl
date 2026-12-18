/**
 * @file OverlayRect.inl
 * @brief Inline implementation of IntersectRects.
 */

#pragma once

#include <OverlayRect.hpp>

#include <Maths/Scalar.hpp>

#include <limits>

constexpr Lumen::FRenderRect2D Lumen::UI::IntersectRects ( const Lumen::FRenderRect2D &InA,
                                                           const Lumen::FRenderRect2D &InB ) noexcept
{
    const Lumen::Int64 Left   = Lumen::Maths::Max<Lumen::Int64>( InA.X, InB.X );
    const Lumen::Int64 Top    = Lumen::Maths::Max<Lumen::Int64>( InA.Y, InB.Y );
    const Lumen::Int64 Right  = Lumen::Maths::Min<Lumen::Int64>( static_cast<Lumen::Int64>( InA.X ) + InA.Width,
                                                                 static_cast<Lumen::Int64>( InB.X ) + InB.Width );
    const Lumen::Int64 Bottom = Lumen::Maths::Min<Lumen::Int64>( static_cast<Lumen::Int64>( InA.Y ) + InA.Height,
                                                                 static_cast<Lumen::Int64>( InB.Y ) + InB.Height );

    constexpr Lumen::Int64 MaxExtent = static_cast<Lumen::Int64>( std::numeric_limits<Lumen::UInt32>::max() );
    const Lumen::Int64 Width         = Right > Left ? Lumen::Maths::Min( Right, Left + MaxExtent ) - Left : 0;
    const Lumen::Int64 Height        = Bottom > Top ? Lumen::Maths::Min( Bottom, Top + MaxExtent ) - Top : 0;
    return { .X      = static_cast<Lumen::Int32>( Left ),
             .Y      = static_cast<Lumen::Int32>( Top ),
             .Width  = static_cast<Lumen::UInt32>( Width ),
             .Height = static_cast<Lumen::UInt32>( Height ) };
}
