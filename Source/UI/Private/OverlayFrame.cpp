/**
 * @file OverlayFrame.cpp
 * @brief Out-of-line members of FRenderOverlayFrame.
 */

#include <UI/OverlayFrame.hpp>

/**
 * Public
 */

void Lumen::UI::FRenderOverlayFrame::Clear () noexcept
{
    Vertices.clear();
    Indices.clear();
    Draws.clear();
}

/* */

Lumen::Bool Lumen::UI::FRenderOverlayFrame::IsEmpty () const noexcept
{
    return Draws.empty();
}
