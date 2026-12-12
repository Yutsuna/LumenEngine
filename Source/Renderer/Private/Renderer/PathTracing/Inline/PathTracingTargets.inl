/**
 * @file PathTracingTargets.inl
 * @brief Small O(1) inline accessors for path tracing render targets.
 */

#pragma once

#include <Renderer/PathTracing/PathTracingTargets.hpp>

/**
 * Public
 */

inline Lumen::PathTracing::EPTTarget Lumen::PathTracing::PingPongTarget ( const EPTTarget InFirst, const UInt32 InIndex ) noexcept
{
    return static_cast<EPTTarget>( static_cast<USize>( InFirst ) + static_cast<USize>( InIndex & 1U ) );
}

/* */

inline const Lumen::RHI::FRHIExtent3D &Lumen::PathTracing::FPTAccumulationTargets::GetInternalExtent () const noexcept
{
    return InternalExtent;
}

/* */

inline const Lumen::TSharedRef<Lumen::RHI::IRHITextureView> &
Lumen::PathTracing::FPTAccumulationTargets::GetView ( const EPTTarget InTarget ) const noexcept
{
    return *Storage.Textures[static_cast<USize>( InTarget )].View;
}

/* */

inline const Lumen::TSharedRef<Lumen::RHI::IRHIBindingSet> &
Lumen::PathTracing::FPTAccumulationTargets::GetHistoryBindingSet ( const UInt32 InHistoryIndex ) const noexcept
{
    return *Storage.BindingSets[static_cast<USize>( InHistoryIndex & 1U )];
}

/* */

inline const Lumen::TSharedRef<Lumen::RHI::IRHIBindingSet> &
Lumen::PathTracing::FPTAccumulationTargets::GetAccumulatedBindingSet ( const UInt32 InHistoryIndex ) const noexcept
{
    return *Storage.BindingSets[2ULL + static_cast<USize>( InHistoryIndex & 1U )];
}

/* */

inline const Lumen::TSharedRef<Lumen::RHI::IRHIBindingSet> &
Lumen::PathTracing::FPTAccumulationTargets::GetFilteredBindingSet ( const UInt32 InFilterIndex,
                                                                    const UInt32 InHistoryIndex ) const noexcept
{
    return *Storage
                .BindingSets[4ULL + 2ULL * static_cast<USize>( InFilterIndex & 1U ) + static_cast<USize>( InHistoryIndex & 1U )];
}
