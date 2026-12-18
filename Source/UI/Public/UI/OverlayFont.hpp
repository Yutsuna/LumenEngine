/**
 * @file OverlayFont.hpp
 * @brief DPI-aware context joining an immutable physical font atlas to logical text metrics.
 */

#pragma once

#include <Core/CoreTypes.hpp>

#include <Memory/SharedPtr.hpp>
#include <Templates/Expected.hpp>

#include <UI/FontAtlas.hpp>

namespace Lumen
{

namespace UI
{

    /**
     * @struct FOverlayFont
     * @brief A physical atlas, its current OS content scale and the logical metrics used for layout.
     */
    struct FOverlayFont final
    {
        TSharedPtr<const FFontAtlas> Atlas;
        Float32 ContentScale = 1.0F;
        Float32 Advance      = 0.0F;
        Float32 LineHeight   = 0.0F;
        UInt64 Generation    = 0ULL;
    };

    /** @return The physical FreeType height of a logical font at InContentScale, or a structured invalid input error. */
    [[nodiscard]] TExpected<UInt32, FFontAtlasError> ResolveOverlayFontPixelHeight ( UInt32 InLogicalPixelHeight,
                                                                                     Float32 InContentScale ) noexcept;

    /** @return A font context whose logical metrics derive from InAtlas and InContentScale. */
    [[nodiscard]] FOverlayFont
    MakeOverlayFont ( TSharedPtr<const FFontAtlas> InAtlas, Float32 InContentScale, UInt64 InGeneration = 0ULL ) noexcept;

} // namespace UI

} // namespace Lumen
