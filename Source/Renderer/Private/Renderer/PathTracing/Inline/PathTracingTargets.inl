/**
 * @file PathTracingTargets.inl
 * @brief Small O(1) inline accessors for the path tracing textures.
 */

#pragma once

#include <Renderer/PathTracing/PathTracingTargets.hpp>

/**
 * Public
 */

template <typename EPair> constexpr EPair Lumen::PathTracing::SelectOfPair ( const EPair InFirst, const UInt32 InIndex ) noexcept
{
    return static_cast<EPair>( static_cast<USize>( InFirst ) + static_cast<USize>( InIndex & 1U ) );
}

/* */

inline const Lumen::RHI::FRHIExtent3D &Lumen::PathTracing::FPTAccumulationTargets::GetInternalExtent () const noexcept
{
    return InternalExtent;
}

/* */

inline Lumen::RHI::FRHIExtent3D Lumen::PathTracing::FPTAccumulationTargets::GetSlotExtent () const noexcept
{
    return ComputeSlotExtent( InternalExtent );
}

/* */

inline const Lumen::TSharedRef<Lumen::RHI::IRHIBindingSet> &
Lumen::PathTracing::FPTAccumulationTargets::GetBindingSet ( const EPTBindingSet InSet ) const noexcept
{
    return *Storage.BindingSets[static_cast<USize>( InSet )];
}
