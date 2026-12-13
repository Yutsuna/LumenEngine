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
    const Lumen::FRenderFrameInput &InFrame,
    const Lumen::FRendererAssets &InAssets,
    const Lumen::UInt64 InMaxBufferBytes,
    Lumen::TVector<Lumen::FRenderGeometryId> &OutWarnedMissingGeometries,
    Lumen::TVector<Lumen::FRenderMaterialId> &OutWarnedFallbackMaterials ) noexcept
    : Frame( InFrame ), Assets( InAssets ), MaxBufferBytes( InMaxBufferBytes ),
      WarnedMissingGeometries( OutWarnedMissingGeometries ), WarnedFallbackMaterials( OutWarnedFallbackMaterials )
{
    /* */
}
