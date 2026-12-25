/**
 * @file CloudShadowHistory.hpp
 * @brief How the shadow of the clouds follows the light: gradually, so that a sun moving fast does not make it blink.
 */

#pragma once

#include <Core/CoreTypes.hpp>
#include <Templates/Optional.hpp>

namespace Lumen
{

namespace Raster
{

    /**
     * @class FCloudShadowHistory
     * @brief Plans when the shadow of the clouds is baked again, and with which weight over the one kept.
     * @details After each change of the environment, every image brings the kept shadow nearer the exact one. Once nothing
     *          visible is left of the past, the exact shadow replaces it and the bakes stop. An image is planned, recorded,
     *          then committed once submitted: one that fails in between leaves the history as it was.
     */
    class FCloudShadowHistory final
    {
    public:

        /** @brief Forgets the kept shadow: the next one replaces it. */
        void Reset () noexcept;

        /**
         * @brief Plans the bake of the next image.
         * @param InGeneration Generation of the environment the image is lit by.
         * @param InImages Images the shadow takes to follow the light, at least 1.
         * @return Weight of the new shadow, in (0, 1]: 1 replaces the one kept. Empty when the kept one is up to date.
         */
        [[nodiscard]] TOptional<Float32> Begin ( UInt64 InGeneration, UInt32 InImages ) noexcept;

        /** @brief Records that the planned image was submitted; does nothing when no bake was planned. */
        void Commit () noexcept;

    private:

        /**
         * @struct FKeptShadow
         * @brief What the texture holds after a bake.
         */
        struct FKeptShadow final
        {
            UInt64 Generation = 0ULL; /**< Of the last environment blended in. */
            Float32 PastShare = 0.0F; /**< Weight the environments before it still have, in [0, 1). */
        };

        TOptional<FKeptShadow> Kept;
        TOptional<FKeptShadow> Pending;
    };

} // namespace Raster

} // namespace Lumen
