/**
 * @file RenderFeature.inl
 * @brief Default IRenderFeature hooks for features that do not need them.
 */

#pragma once

#include <Renderer/Execution/RenderFeature.hpp>

/**
 * Public
 */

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
