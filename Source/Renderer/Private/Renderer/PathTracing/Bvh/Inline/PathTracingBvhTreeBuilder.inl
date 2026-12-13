/**
 * @file PathTracingBvhTreeBuilder.inl
 * @brief Inline implementation of the BVH tree builder accessors.
 */

#pragma once

#include <Renderer/PathTracing/Bvh/PathTracingBvhTreeBuilder.hpp>

/**
 * Public
 */

inline Lumen::UInt32 Lumen::PathTracing::FPTBvhNodeRange::Count () const noexcept
{
    return End - Begin;
}

/* */

inline Lumen::PathTracing::FPTBvhTreeBuilder::FPTBvhTreeBuilder ( TSpan<const FPTBvhTriangle> InWork,
                                                                  const FPTBuildOptions &InOptions,
                                                                  FPTScene &InOutScene,
                                                                  TVector<UInt32> &OutSourceToOutput ) noexcept
    : Work( InWork ), Options( InOptions ), Scene( InOutScene ), SourceToOutput( OutSourceToOutput )
{
    /* */
}
