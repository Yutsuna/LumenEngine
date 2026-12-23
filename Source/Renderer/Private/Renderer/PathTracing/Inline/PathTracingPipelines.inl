/**
 * @file PathTracingPipelines.inl
 * @brief Small O(1) inline accessors of the path tracing pipelines.
 */

#pragma once

#include <Renderer/PathTracing/PathTracingPipelines.hpp>

/**
 * Public
 */

inline const Lumen::TSharedRef<Lumen::RHI::IRHIPipeline> &
Lumen::PathTracing::FPTPipelines::GetKernel ( const EPathTracingKernel InKernel ) const noexcept
{
    return Kernels[static_cast<USize>( InKernel )];
}

/* */

inline const Lumen::TSharedRef<Lumen::RHI::IRHIPipeline> &Lumen::PathTracing::FPTPipelines::GetPresent () const noexcept
{
    return Present;
}

/* */

inline const Lumen::TSharedRef<Lumen::RHI::IRHIBindingLayout> &Lumen::PathTracing::FPTPipelines::GetSceneLayout () const noexcept
{
    return SceneLayout;
}

/* */

inline const Lumen::PathTracing::FPTTargetLayout &Lumen::PathTracing::FPTPipelines::GetTargetLayout () const noexcept
{
    return TargetLayout;
}
