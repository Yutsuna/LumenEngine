/**
 * @file PathTracingTargets.inl
 * @brief Small O(1) inline accessors for path tracing accumulation targets.
 */

#pragma once

#include <Renderer/PathTracing/PathTracingTargets.hpp>

/**
 * Public
 */

inline const Lumen::RHI::FRHIExtent3D &Lumen::PathTracing::FPTAccumulationTargets::GetInternalExtent () const noexcept
{
    return InternalExtent;
}

/* */

inline const Lumen::TSharedRef<Lumen::RHI::IRHITextureView> &
Lumen::PathTracing::FPTAccumulationTargets::GetView ( const USize InSlotIndex ) const noexcept
{
    return *Slots[InSlotIndex].View;
}

/* */

inline const Lumen::TSharedRef<Lumen::RHI::IRHIBindingSet> &
Lumen::PathTracing::FPTAccumulationTargets::GetBindingSet ( const USize InSlotIndex ) const noexcept
{
    return *Slots[InSlotIndex].SampleBindingSet;
}
