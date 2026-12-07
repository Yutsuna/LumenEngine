/**
 * @file RenderPassEncoderAdapter.inl
 * @brief Inline implementation of Lumen::FRenderPassEncoderAdapter.
 */

#include <Renderer/Backend/RenderPassEncoderAdapter.hpp>

/**
 * Public
 */

inline Lumen::RHI::IRHICommandList &Lumen::FRenderPassEncoderAdapter::GetCommandList () const noexcept
{
    return CommandList;
}
