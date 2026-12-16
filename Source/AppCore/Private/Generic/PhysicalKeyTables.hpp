/**
 * @file PhysicalKeyTables.hpp
 * @brief Hardware key codes to layout-independent keys (US-QWERTY positions), free of platform headers.
 */

#pragma once

#include <Core/CoreTypes.hpp>

#include <Generic/GenericApplicationInput.hpp>

#include <Memory/Span.hpp>

namespace Lumen
{

/** NOTE: High byte marking an extended (E0 prefixed) set 1 scan code in FPhysicalKeyRow::SetOne. */
inline constexpr UInt16 ExtendedScanCodePrefix = 0xE000U;

/**
 * @struct FPhysicalKeyRow
 * @brief One physical key under both hardware numbering schemes; a zero code means "not reported".
 */
struct FPhysicalKeyRow final
{
    UInt16 SetOne   = 0U; /**< PC set 1 scan code (Win32), ExtendedScanCodePrefix included. */
    UInt16 Usb      = 0U; /**< USB HID keyboard usage (SDL scancode). */
    EKeys::Type Key = EKeys::Unknown;
};

/** @brief The single table both translations read. */
[[nodiscard]] TSpan<const FPhysicalKeyRow> GetPhysicalKeyTable () noexcept;

/** @brief Translates a PC set 1 scan code; EKeys::Unknown when unmapped. */
[[nodiscard]] EKeys::Type TranslateSetOneScanCode ( UInt32 InScanCode, Bool bInExtended ) noexcept;

/** @brief Translates a USB HID keyboard usage; EKeys::Unknown when unmapped. */
[[nodiscard]] EKeys::Type TranslateUsbScancode ( UInt32 InScancode ) noexcept;

} // namespace Lumen
