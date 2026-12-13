/**
 * @file PathTracingSceneGpuUploader.inl
 * @brief Inline implementation of the path tracing scene GPU uploader.
 */

#pragma once

#include <Renderer/PathTracing/Scene/PathTracingSceneGpuUploader.hpp>

/**
 * Public
 */

inline Lumen::PathTracing::FPTSceneGpuUploader::FPTSceneGpuUploader (
    Lumen::RHI::IRHIDevice &InDevice,
    Lumen::RHI::IRHIQueue &InQueue,
    const Lumen::TSharedRef<Lumen::RHI::IRHIBindingLayout> &InSceneLayout,
    const Lumen::TArray<Lumen::UInt32, Lumen::PathTracing::SceneBufferSlotCount> &InSlotOrder,
    const Lumen::UInt64 InMaxBufferBytes,
    const Lumen::PathTracing::FPTScene &InScene ) noexcept
    : Device( InDevice ), Queue( InQueue ), SceneBindingLayout( InSceneLayout ), SlotOrder( InSlotOrder ),
      MaxBufferBytes( InMaxBufferBytes ), Scene( InScene )
{
    /* */
}
