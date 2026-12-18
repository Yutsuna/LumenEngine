/**
 * @file OverlayBuilder.hpp
 * @brief Records rectangles and text into a FRenderOverlayFrame.
 */

#pragma once

#include <Core/CoreTypes.hpp>

#include <Maths/Color.hpp>
#include <Maths/Vec.hpp>

#include <Renderer/Execution/RenderFeature.hpp>

#include <String/String.hpp>
#include <String/StringView.hpp>

#include <Templates/Vector.hpp>

#include <UI/OverlayFont.hpp>
#include <UI/OverlayFrame.hpp>

namespace Lumen
{

namespace UI
{

    /**
     * @class FOverlayBuilder
     * @brief Turns shapes and UTF-8 text into overlay geometry.
     */
    class FOverlayBuilder final
    {
    public:

        explicit FOverlayBuilder ( const FOverlayFont &InFont ) noexcept;

        /** @brief Starts a new frame: drops the geometry and the scissor stack, keeps the capacity. */
        void Reset () noexcept;

        void AddRect ( const Maths::FVec2f &InPosition, const Maths::FVec2f &InSize, const Maths::FColor &InColor ) noexcept;

        /**
         * @brief Appends a rectangle filled by a vertical gradient from InTop at its top edge to InBottom at its bottom edge.
         * @details One quad whose vertex colors interpolate across its surface: no banding appears at any height.
         */
        void AddVerticalGradient ( const Maths::FVec2f &InPosition,
                                   const Maths::FVec2f &InSize,
                                   const Maths::FColor &InTop,
                                   const Maths::FColor &InBottom ) noexcept;

        /**
         * @brief Appends a rectangle filled by a horizontal gradient from InLeft at its left edge to InRight at its right edge.
         * @details One quad whose vertex colors interpolate across its surface: no banding appears at any width.
         */
        void AddHorizontalGradient ( const Maths::FVec2f &InPosition,
                                     const Maths::FVec2f &InSize,
                                     const Maths::FColor &InLeft,
                                     const Maths::FColor &InRight ) noexcept;

        /**
         * @brief Appends InText with the top-left of its first cell at InPosition.
         * @details `\n` starts a new line, `\t` advances to the next multiple of four cells; malformed UTF-8 draws
         *          the fallback glyph for each bad byte.
         * @return The x coordinate the pen ends at after the last character of the last line.
         */
        Float32 AddText ( const Maths::FVec2f &InPosition, FStringView InText, const Maths::FColor &InColor ) noexcept;

        /** @return The width InText occupies on its longest line, in logical UI units. */
        [[nodiscard]] Float32 MeasureText ( FStringView InText ) const noexcept;

        [[nodiscard]] Float32 GetAdvance () const noexcept;
        [[nodiscard]] Float32 GetLineHeight () const noexcept;
        [[nodiscard]] UInt64 GetFontGeneration () const noexcept;

        /** @brief Clips what follows to a logical rectangle converted and snapped to physical pixels. */
        void PushScissor ( const FRenderRect2D &InRect ) noexcept;
        void PopScissor () noexcept;

        [[nodiscard]] const FRenderOverlayFrame &GetFrame () const noexcept;

        /** @return The frame being built, for callers that move it into a layer. */
        [[nodiscard]] FRenderOverlayFrame &GetMutableFrame () noexcept;

    private:

        void AppendQuad ( const Maths::FVec2f &InMin,
                          const Maths::FVec2f &InMax,
                          const Maths::FVec2f &InUVMin,
                          const Maths::FVec2f &InUVMax,
                          const Maths::FColor &InTopLeftColor,
                          const Maths::FColor &InTopRightColor,
                          const Maths::FColor &InBottomLeftColor,
                          const Maths::FColor &InBottomRightColor ) noexcept;

        FOverlayFont Font;
        FRenderOverlayFrame Frame;
        TVector<FRenderRect2D> ScissorStack;
    };

} // namespace UI

} // namespace Lumen
