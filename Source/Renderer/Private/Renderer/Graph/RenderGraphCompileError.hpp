/**
 * @file RenderGraphCompileError.hpp
 * @brief Shared structured compile-error construction for render graph stages.
 */

#pragma once

#include <Renderer/Graph/RenderGraphTypes.hpp>

namespace Lumen
{

/** @brief Builds a compile failure carrying stable graph coordinates; omitted coordinates stay invalid. */
[[nodiscard]] inline TUnexpected<FRenderError>
MakeCompileError ( const ERenderErrorCode InCode,
                   const UInt32 InPass        = InvalidRenderPassOrdinal,
                   const UInt32 InResource    = InvalidRenderResourceIndex,
                   const UInt32 InRelatedPass = InvalidRenderPassOrdinal ) noexcept;

} // namespace Lumen

#include "Inline/RenderGraphCompileError.inl"
