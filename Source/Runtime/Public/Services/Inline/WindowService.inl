/**
 * @file WindowService.inl
 * @brief Shared 2D window-extent construction for the window service topics.
 */

#pragma once

inline Lumen::FRenderExtent3D Lumen::MakeWindowExtent ( const UInt32 InWidth, const UInt32 InHeight ) noexcept
{
    return { .Width = InWidth, .Height = InHeight, .Depth = 1U };
}
