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

#include <UI/FontAtlas.hpp>
#include <UI/OverlayFrame.hpp>

namespace Lumen
{

namespace UI
{

    /**
     * @class FOverlayBuilder
     * @brief Turns shapes and UTF-8 text into overlay geometry.
     * @details Coordinates are pixels with the origin at the top-left and y down. Colors are straight
     *          `Maths::FColor` in [0, 1]; the builder premultiplies them with `FColor::Premultiplied`. Everything
     *          is appended in call order, so later shapes draw over earlier ones. Nothing allocates once Reset
     *          has been called on a builder that already held a frame of the same size. The atlas must outlive the
     *          builder.
     */
    class FOverlayBuilder final
    {
    public:

        explicit FOverlayBuilder ( const FFontAtlas &InAtlas ) noexcept;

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

        /** @return The width InText occupies on its longest line, in pixels. */
        [[nodiscard]] Float32 MeasureText ( FStringView InText ) const noexcept;

        /** @brief Clips what follows to InRect, intersected with the scissor already in effect. */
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

        const FFontAtlas *Atlas = nullptr;
        FRenderOverlayFrame Frame;
        TVector<FRenderRect2D> ScissorStack;
    };

} // namespace UI

} // namespace Lumen
