/**
 * @file PathTracingSceneResources.inl
 * @brief Inline accessors for path tracing scene GPU buffers.
 */

#pragma once

#include <Renderer/PathTracing/Scene/PathTracingSceneResources.hpp>

/**
 * Public
 */

inline const Lumen::TSharedRef<Lumen::RHI::IRHIBindingSet> &
Lumen::PathTracing::FPTSceneGpuResources::GetBindingSet () const noexcept
{
    return BindingSet;
}

/* */

inline const Lumen::PathTracing::FPTSceneCounts &Lumen::PathTracing::FPTSceneGpuResources::GetCounts () const noexcept
{
    return Counts;
}

/* */

inline Lumen::TSpan<const Lumen::UInt32> Lumen::PathTracing::FPTSceneGpuResources::GetSlotOrder () const noexcept
{
    return { SlotOrder.data(), SlotOrder.size() };
}
