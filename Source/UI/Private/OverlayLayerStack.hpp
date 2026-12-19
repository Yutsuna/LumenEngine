/**
 * @file OverlayLayerStack.hpp
 * @brief Named overlay layers and their composition into one frame.
 */

#pragma once

#include <Core/CoreTypes.hpp>

#include <String/String.hpp>
#include <String/StringView.hpp>

#include <Templates/Vector.hpp>

#include <UI/OverlayFrame.hpp>
#include <UI/OverlayService.hpp>

namespace Lumen
{

namespace UI
{

    /**
     * @class FOverlayLayerStack
     * @brief Layers sorted by ascending Order (ties keep the order of their first submission), merged on demand.
     */
    class FOverlayLayerStack final
    {
    public:

        /** @brief Adds the layer, or replaces the frame (and order) of the layer with the same name. */
        void Submit ( const FOverlayLayer &InLayer ) noexcept;

        /** @return True when a layer of that name existed. */
        [[nodiscard]] Bool Remove ( FStringView InName ) noexcept;

        [[nodiscard]] Bool IsEmpty () const noexcept;
        [[nodiscard]] USize GetCount () const noexcept;

        /**
         * @brief Rewrites OutFrame with every layer in composite order.
         * @details Indices are rebased onto the merged vertex array and draws onto the merged index array, so the
         *          merged frame is exactly what drawing the layers one after the other would produce. Layers of another
         *          font generation are excluded. OutFrame keeps its capacity.
         */
        void Merge ( FRenderOverlayFrame &OutFrame, UInt64 InFontGeneration = 0ULL ) const noexcept;

    private:

        struct FEntry final
        {
            FString Name;
            Int32 Order           = 0;
            UInt64 FontGeneration = 0ULL;
            FRenderOverlayFrame Frame;
        };

        void SortByOrder () noexcept;

        TVector<FEntry> Entries;
    };

} // namespace UI

} // namespace Lumen
