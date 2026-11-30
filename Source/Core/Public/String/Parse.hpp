/**
 * @file Parse.hpp
 * @brief Safe base-10 numeric parsing without throwing conversions.
 */

#pragma once

#include <Core/CoreTypes.hpp>
#include <CoreExport.hpp>

#include <String/StringView.hpp>
#include <Templates/Optional.hpp>

namespace Lumen
{

/** @brief Reads one base-10 UInt32 at InOutOffset, skipping leading whitespace. */
[[nodiscard]] CORE_EXPORT Bool ReadNumber ( FStringView InText, USize &InOutOffset, UInt32 &OutValue ) noexcept;

/** @brief Parses a whole base-10 UInt32; absence or trailing text yields an empty value. */
[[nodiscard]] CORE_EXPORT TOptional<UInt32> ParseNumber ( FStringView InText ) noexcept;

} // namespace Lumen
