/**
 * @file PathTracingBvhEmissiveExtractor.inl
 * @brief Inline implementation of the BVH emissive extractor accessors.
 */

#pragma once

#include <Renderer/PathTracing/Bvh/PathTracingBvhEmissiveExtractor.hpp>

/**
 * Public
 */

inline Lumen::PathTracing::FPTBvhEmissiveExtractor::FPTBvhEmissiveExtractor ( TSpan<const FPTBvhTriangle> InWork,
                                                                              TSpan<const UInt32> InSourceToOutput,
                                                                              TSpan<const Lighting::FPackedSurface> InSurfaces,
                                                                              TVector<FPTPackedEmissive> &OutEmissives ) noexcept
    : Work( InWork ), SourceToOutput( InSourceToOutput ), Surfaces( InSurfaces ), Emissives( OutEmissives )
{
    /* */
}
