/**
 * @file RenderGraphTypes.inl
 * @brief Implementation of the types for the render graph.
 */

#pragma once

#include <Renderer/Graph/RenderGraphTypes.hpp>

/**
 * Public
 */

/**
 * FRenderPassHandle
 */

constexpr Lumen::Bool Lumen::FRenderPassHandle::IsValid () const noexcept
{
    return Ordinal != InvalidRenderPassOrdinal;
}

/**
 * FRenderTransition
 */

constexpr Lumen::Bool Lumen::FRenderTransition::IsQueueTransfer () const noexcept
{
    return SourceQueue != DestinationQueue;
}
