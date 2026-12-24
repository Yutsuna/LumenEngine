/**
 * @file RenderPipelineState.inl
 * @brief Inline implementation of RenderPipelineState.hpp.
 */

#pragma once

#include <Renderer/Execution/RenderPipelineState.hpp>

/**
 * Public
 */

constexpr Lumen::FRenderBlendState Lumen::FRenderBlendState::PremultipliedAlpha () noexcept
{
    return { .bEnabled         = true,
             .SourceColor      = ERenderBlendFactor::One,
             .DestinationColor = ERenderBlendFactor::InverseSourceAlpha,
             .SourceAlpha      = ERenderBlendFactor::One,
             .DestinationAlpha = ERenderBlendFactor::InverseSourceAlpha };
}

/* */

constexpr Lumen::FRenderBlendState Lumen::FRenderBlendState::Additive () noexcept
{
    return { .bEnabled         = true,
             .SourceColor      = ERenderBlendFactor::One,
             .DestinationColor = ERenderBlendFactor::One,
             .SourceAlpha      = ERenderBlendFactor::One,
             .DestinationAlpha = ERenderBlendFactor::One };
}
