/**
 * @file RenderGraphCompileError.in
 * @brief Inline implementation of compile-error construction for render graph stages.
 */

#pragma once

#include <Renderer/Graph/RenderGraphCompileError.hpp>

/**
 * Public
 */

inline Lumen::TUnexpected<Lumen::FRenderError> Lumen::MakeCompileError ( const ERenderErrorCode InCode,
                                                                         const UInt32 InPass,
                                                                         const UInt32 InResource,
                                                                         const UInt32 InRelatedPass ) noexcept
{
    return MakeUnexpected<FRenderError>(
        FRenderError{ .Code = InCode, .PassOrdinal = InPass, .ResourceIndex = InResource, .RelatedPassOrdinal = InRelatedPass } );
}
