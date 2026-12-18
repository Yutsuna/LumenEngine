/**
 * @file RenderFeature.inl
 * @brief Default IRenderFeature hooks for features that do not need them.
 */

#pragma once

#include <Renderer/Execution/RenderFeature.hpp>

#include <Maths/Scalar.hpp>

/**
 * Public
 */

constexpr Lumen::Bool Lumen::FRenderRect2D::IsValid () const noexcept
{
    return Width > 0U and Height > 0U;
}

/* */

constexpr Lumen::FRenderRect2D Lumen::FRenderRect2D::Intersect ( const FRenderRect2D &InOther ) const noexcept
{
    const Int64 Left   = Maths::Max<Int64>( static_cast<Int64>( X ), static_cast<Int64>( InOther.X ) );
    const Int64 Top    = Maths::Max<Int64>( static_cast<Int64>( Y ), static_cast<Int64>( InOther.Y ) );
    const Int64 Right  = Maths::Min<Int64>( static_cast<Int64>( X ) + Width, static_cast<Int64>( InOther.X ) + InOther.Width );
    const Int64 Bottom = Maths::Min<Int64>( static_cast<Int64>( Y ) + Height, static_cast<Int64>( InOther.Y ) + InOther.Height );

    /**
     * INFO: Rectangles apart on one axis only share nothing: both extents are then zero. An overlap is never larger than
     *       either rectangle, so its extents fit their type.
     */
    const Bool bOverlap = Right > Left and Bottom > Top;
    return { .X      = static_cast<Int32>( Left ),
             .Y      = static_cast<Int32>( Top ),
             .Width  = bOverlap ? static_cast<UInt32>( Right - Left ) : 0U,
             .Height = bOverlap ? static_cast<UInt32>( Bottom - Top ) : 0U };
}

/* */

inline Lumen::FRenderExtensionExpected Lumen::IRenderFeature::Resize ( const FRenderExtent3D &InExtent ) noexcept
{
    static_cast<void>( InExtent );
    return {};
}

/* */

inline void Lumen::IRenderFeature::Commit ( UInt64 InTimelineValue, FRenderFrameStatus &InOutStatus ) noexcept
{
    static_cast<void>( InTimelineValue );
    static_cast<void>( InOutStatus );
}
