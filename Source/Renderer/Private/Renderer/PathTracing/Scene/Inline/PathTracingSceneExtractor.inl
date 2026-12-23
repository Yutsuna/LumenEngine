/**
 * @file PathTracingSceneExtractor.inl
 * @brief Inline implementation of the path tracing scene extractor.
 */

#pragma once

#include <Renderer/PathTracing/Scene/PathTracingSceneExtractor.hpp>

/**
 * Public
 */

inline Lumen::PathTracing::FPTSceneExtractor::FPTSceneExtractor (
    const FRenderFrameInput &InFrame,
    const FRendererAssets &InAssets,
    const UInt64 InMaxBufferBytes,
    TVector<FRenderGeometryId> &OutWarnedMissingGeometries,
    TVector<FRenderMaterialId> &OutWarnedFallbackMaterials ) noexcept
    : Frame( InFrame ), Assets( InAssets ), MaxBufferBytes( InMaxBufferBytes ),
      WarnedMissingGeometries( OutWarnedMissingGeometries ), WarnedFallbackMaterials( OutWarnedFallbackMaterials )
{
    /* */
}
