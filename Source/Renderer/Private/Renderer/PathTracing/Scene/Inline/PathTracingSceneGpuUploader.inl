/**
 * @file PathTracingSceneGpuUploader.inl
 * @brief Inline implementation of the path tracing scene GPU uploader.
 */

#pragma once

#include <Renderer/PathTracing/Scene/PathTracingSceneGpuUploader.hpp>

/**
 * Public
 */

inline Lumen::PathTracing::FPTSceneGpuUploader::FPTSceneGpuUploader ( RHI::IRHIDevice &InDevice,
                                                                      RHI::IRHIQueue &InQueue,
                                                                      const TSharedRef<RHI::IRHIBindingLayout> &InSceneLayout,
                                                                      const TArray<UInt32, SceneBufferSlotCount> &InSlotOrder,
                                                                      const UInt64 InMaxBufferBytes,
                                                                      const FPTScene &InScene ) noexcept
    : Device( InDevice ), Queue( InQueue ), SceneBindingLayout( InSceneLayout ), SlotOrder( InSlotOrder ),
      MaxBufferBytes( InMaxBufferBytes ), Scene( InScene )
{
    /* */
}
