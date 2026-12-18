/**
 * @file ConsoleCurtain.hpp
 * @brief The drop-down motion of the console.
 */

#pragma once

#include <Core/CoreTypes.hpp>

namespace Lumen
{

namespace DevConsole
{

    /**
     * @class FConsoleCurtain
     * @brief Whether the console is open, and how far down it is while it opens or closes.
     */
    class FConsoleCurtain final
    {
    public:

        void Open () noexcept;
        void Close () noexcept;

    public:

        /** @brief Whether it is open or opening: that is when it takes the keyboard. */
        [[nodiscard]] Bool IsOpen () const noexcept;

        /** @brief Whether it is closed and nothing of it shows any more. */
        [[nodiscard]] Bool IsHidden () const noexcept;

        /**
         * @brief Moves the curtain by InDeltaSeconds of its travel.
         * @return Whether it moved.
         */
        Bool Advance ( Float64 InDeltaSeconds ) noexcept;

        /** @brief The part of the curtain that shows, from zero to one, slowing down at both ends. */
        [[nodiscard]] Float32 GetOpening () const noexcept;

    private:

        Float32 Progress = 0.0F;
        Bool bOpen       = false;
    };

} // namespace DevConsole

} // namespace Lumen
