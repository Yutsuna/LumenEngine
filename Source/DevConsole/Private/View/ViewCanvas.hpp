/**
 * @file ViewCanvas.hpp
 * @brief What every view of the module lays out on: the window and the overlay font that fits it.
 */

#pragma once

#include <Core/CoreTypes.hpp>

#include <Engine/EngineBus.hpp>

#include <Renderer/Execution/RenderFrameTypes.hpp>

#include <String/StringView.hpp>

#include <Templates/Optional.hpp>

#include <UI/OverlayFont.hpp>

namespace Lumen
{

struct FGenericWindowMetrics;

namespace DevConsole
{

    /**
     * @class FViewCanvas
     * @brief Follows the window for one view and acquires its font again when the content scale changes.
     */
    class FViewCanvas final
    {
    public:

        /** @param InView Names the view to the overlay and in the log; outlives the canvas. */
        explicit FViewCanvas ( FStringView InView ) noexcept;

        /** @brief Takes the size and content scale of the window. A font that was refused may be asked again. */
        void SetWindow ( const FGenericWindowMetrics &InMetrics ) noexcept;

        /**
         * @brief Acquires the overlay font, only when the last one no longer fits the window.
         * @return The new font, to build a painter with. Empty when there is nothing new; a refusal is logged once.
         */
        [[nodiscard]] TOptional<UI::FOverlayFont> AcquireFont ( Runtime::FEngineBus &InBus ) noexcept;

        /** @brief Logical size of the window; zero without a window. */
        [[nodiscard]] const FRenderExtent3D &GetExtent () const noexcept;

    private:

        FStringView View;
        FRenderExtent3D Extent{ .Width = 0U, .Height = 0U };
        Float32 ContentScale = 1.0F;
        Bool bFontNeeded     = true;
        Bool bFontRefused    = false;
    };

} // namespace DevConsole

} // namespace Lumen
