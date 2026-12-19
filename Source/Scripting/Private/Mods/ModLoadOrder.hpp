/**
 * @file ModLoadOrder.hpp
 * @brief The order mods load in, and the ones that cannot.
 */

#pragma once

#include <Core/CoreTypes.hpp>

#include <Memory/Span.hpp>

#include <Scripting/ModDescriptor.hpp>

#include <String/String.hpp>

#include <Templates/Vector.hpp>

namespace Lumen
{

namespace Scripting
{

    /**
     * @struct FModOrder
     * @brief Which mods can load, in which order, and why the others cannot.
     */
    struct FModOrder final
    {
        TVector<UInt32> Order;    /**< Indices of the loadable mods, every mod after the mods it depends on. */
        TVector<FString> Refusal; /**< One per input mod; empty when the mod can load. */
    };

    /**
     * @brief Orders InMods by their `Dependencies` (names compare in any case).
     * @details Refused: a mod naming a mod that is not there, a mod depending on a refused mod, and every mod a
     *          dependency cycle blocks (the refusal lists them). The others still load, in a deterministic order:
     *          dependencies first, then the order of InMods.
     */
    [[nodiscard]] FModOrder OrderMods ( TSpan<const FModDescriptor> InMods ) noexcept;

} // namespace Scripting

} // namespace Lumen
