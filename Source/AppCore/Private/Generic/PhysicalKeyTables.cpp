/**
 * @file PhysicalKeyTables.cpp
 * @brief Physical key table and its two lookups.
 */

#include <Generic/PhysicalKeyTables.hpp>

#include <Algo/Find.hpp>

/**
 * Private
 */

namespace
{

/**
 * NOTE: Positional rows on purpose: this is a table, field names on every cell would drown it.
 */
/** NOLINTBEGIN(modernize-use-designated-initializers) */
// clang-format off
constexpr Lumen::FPhysicalKeyRow PhysicalKeyRows[] = {
    /** Letters */
    { 0x001E,  4, Lumen::EKeys::A }, { 0x0030,  5, Lumen::EKeys::B }, { 0x002E,  6, Lumen::EKeys::C },
    { 0x0020,  7, Lumen::EKeys::D }, { 0x0012,  8, Lumen::EKeys::E }, { 0x0021,  9, Lumen::EKeys::F },
    { 0x0022, 10, Lumen::EKeys::G }, { 0x0023, 11, Lumen::EKeys::H }, { 0x0017, 12, Lumen::EKeys::I },
    { 0x0024, 13, Lumen::EKeys::J }, { 0x0025, 14, Lumen::EKeys::K }, { 0x0026, 15, Lumen::EKeys::L },
    { 0x0032, 16, Lumen::EKeys::M }, { 0x0031, 17, Lumen::EKeys::N }, { 0x0018, 18, Lumen::EKeys::O },
    { 0x0019, 19, Lumen::EKeys::P }, { 0x0010, 20, Lumen::EKeys::Q }, { 0x0013, 21, Lumen::EKeys::R },
    { 0x001F, 22, Lumen::EKeys::S }, { 0x0014, 23, Lumen::EKeys::T }, { 0x0016, 24, Lumen::EKeys::U },
    { 0x002F, 25, Lumen::EKeys::V }, { 0x0011, 26, Lumen::EKeys::W }, { 0x002D, 27, Lumen::EKeys::X },
    { 0x0015, 28, Lumen::EKeys::Y }, { 0x002C, 29, Lumen::EKeys::Z },

    /** Digit row */
    { 0x0002, 30, Lumen::EKeys::Num1 }, { 0x0003, 31, Lumen::EKeys::Num2 }, { 0x0004, 32, Lumen::EKeys::Num3 },
    { 0x0005, 33, Lumen::EKeys::Num4 }, { 0x0006, 34, Lumen::EKeys::Num5 }, { 0x0007, 35, Lumen::EKeys::Num6 },
    { 0x0008, 36, Lumen::EKeys::Num7 }, { 0x0009, 37, Lumen::EKeys::Num8 }, { 0x000A, 38, Lumen::EKeys::Num9 },
    { 0x000B, 39, Lumen::EKeys::Num0 },

    /** Editing and punctuation */
    { 0x001C, 40, Lumen::EKeys::Enter },        { 0x0001, 41, Lumen::EKeys::Escape },
    { 0x000E, 42, Lumen::EKeys::Backspace },    { 0x000F, 43, Lumen::EKeys::Tab },
    { 0x0039, 44, Lumen::EKeys::Spacebar },     { 0x000C, 45, Lumen::EKeys::Minus },
    { 0x000D, 46, Lumen::EKeys::Equals },       { 0x001A, 47, Lumen::EKeys::LeftBracket },
    { 0x001B, 48, Lumen::EKeys::RightBracket }, { 0x002B, 49, Lumen::EKeys::Backslash },
    { 0x0000, 50, Lumen::EKeys::Backslash },    { 0x0027, 51, Lumen::EKeys::Semicolon },
    { 0x0028, 52, Lumen::EKeys::Apostrophe },   { 0x0029, 53, Lumen::EKeys::GraveAccent },
    { 0x0033, 54, Lumen::EKeys::Comma },        { 0x0034, 55, Lumen::EKeys::Period },
    { 0x0035, 56, Lumen::EKeys::Slash },        { 0x003A, 57, Lumen::EKeys::CapsLock },
    { 0x0056, 100, Lumen::EKeys::Backslash },

    /** Function keys */
    { 0x003B,  58, Lumen::EKeys::F1 },  { 0x003C,  59, Lumen::EKeys::F2 },  { 0x003D,  60, Lumen::EKeys::F3 },
    { 0x003E,  61, Lumen::EKeys::F4 },  { 0x003F,  62, Lumen::EKeys::F5 },  { 0x0040,  63, Lumen::EKeys::F6 },
    { 0x0041,  64, Lumen::EKeys::F7 },  { 0x0042,  65, Lumen::EKeys::F8 },  { 0x0043,  66, Lumen::EKeys::F9 },
    { 0x0044,  67, Lumen::EKeys::F10 }, { 0x0057,  68, Lumen::EKeys::F11 }, { 0x0058,  69, Lumen::EKeys::F12 },
    { 0x0064, 104, Lumen::EKeys::F13 }, { 0x0065, 105, Lumen::EKeys::F14 }, { 0x0066, 106, Lumen::EKeys::F15 },
    { 0x0067, 107, Lumen::EKeys::F16 }, { 0x0068, 108, Lumen::EKeys::F17 }, { 0x0069, 109, Lumen::EKeys::F18 },
    { 0x006A, 110, Lumen::EKeys::F19 }, { 0x006B, 111, Lumen::EKeys::F20 }, { 0x006C, 112, Lumen::EKeys::F21 },
    { 0x006D, 113, Lumen::EKeys::F22 }, { 0x006E, 114, Lumen::EKeys::F23 }, { 0x0076, 115, Lumen::EKeys::F24 },

    /** System and navigation: Win32 reports Pause without the extended flag and NumLock with it. */
    { 0xE037, 70, Lumen::EKeys::PrintScreen }, { 0x0054,  0, Lumen::EKeys::PrintScreen },
    { 0x0046, 71, Lumen::EKeys::ScrollLock },  { 0x0045, 72, Lumen::EKeys::Pause },
    { 0xE046,  0, Lumen::EKeys::Pause },       { 0xE052, 73, Lumen::EKeys::Insert },
    { 0xE047, 74, Lumen::EKeys::Home },        { 0xE049, 75, Lumen::EKeys::PageUp },
    { 0xE053, 76, Lumen::EKeys::Delete },      { 0xE04F, 77, Lumen::EKeys::End },
    { 0xE051, 78, Lumen::EKeys::PageDown },    { 0xE04D, 79, Lumen::EKeys::Right },
    { 0xE04B, 80, Lumen::EKeys::Left },        { 0xE050, 81, Lumen::EKeys::Down },
    { 0xE048, 82, Lumen::EKeys::Up },

    /** Numpad */
    { 0xE045,  83, Lumen::EKeys::NumLock },     { 0xE035,  84, Lumen::EKeys::NumPadDivide },
    { 0x0037,  85, Lumen::EKeys::NumPadMultiply }, { 0x004A, 86, Lumen::EKeys::NumPadMinus },
    { 0x004E,  87, Lumen::EKeys::NumPadPlus },  { 0xE01C,  88, Lumen::EKeys::NumPadEnter },
    { 0x004F,  89, Lumen::EKeys::NumPad1 },     { 0x0050,  90, Lumen::EKeys::NumPad2 },
    { 0x0051,  91, Lumen::EKeys::NumPad3 },     { 0x004B,  92, Lumen::EKeys::NumPad4 },
    { 0x004C,  93, Lumen::EKeys::NumPad5 },     { 0x004D,  94, Lumen::EKeys::NumPad6 },
    { 0x0047,  95, Lumen::EKeys::NumPad7 },     { 0x0048,  96, Lumen::EKeys::NumPad8 },
    { 0x0049,  97, Lumen::EKeys::NumPad9 },     { 0x0052,  98, Lumen::EKeys::NumPad0 },
    { 0x0053,  99, Lumen::EKeys::NumPadPeriod }, { 0x0059, 103, Lumen::EKeys::NumPadEquals },

    /** Application, power and volume */
    { 0xE05D, 101, Lumen::EKeys::Application }, { 0xE05E, 102, Lumen::EKeys::Power },
    { 0xE020, 127, Lumen::EKeys::Mute },        { 0xE030, 128, Lumen::EKeys::VolumeUp },
    { 0xE02E, 129, Lumen::EKeys::VolumeDown },

    /** Modifiers */
    { 0x001D, 224, Lumen::EKeys::LeftControl },  { 0x002A, 225, Lumen::EKeys::LeftShift },
    { 0x0038, 226, Lumen::EKeys::LeftAlt },      { 0xE05B, 227, Lumen::EKeys::LeftGui },
    { 0xE01D, 228, Lumen::EKeys::RightControl }, { 0x0036, 229, Lumen::EKeys::RightShift },
    { 0xE038, 230, Lumen::EKeys::RightAlt },     { 0xE05C, 231, Lumen::EKeys::RightGui },
};
// clang-format on
/** NOLINTEND(modernize-use-designated-initializers) */

/* */

/** @brief Key of the first row whose column matches InCode; zero never matches (it marks a missing code). */
Lumen::EKeys::Type FindPhysicalKey ( const Lumen::UInt32 InCode, Lumen::UInt16 Lumen::FPhysicalKeyRow::*const InColumn ) noexcept
{
    if ( InCode == 0U )
    {
        return Lumen::EKeys::Unknown;
    }

    return Lumen::Algo::FindIfOrNone( Lumen::GetPhysicalKeyTable(),
                                      [InCode, InColumn] ( const Lumen::FPhysicalKeyRow &InRow ) noexcept -> Lumen::Bool
    {
        return InRow.*InColumn == InCode;
    } )
        .Transform( [] ( const Lumen::FPhysicalKeyRow &InRow ) noexcept -> Lumen::EKeys::Type
    {
        return InRow.Key;
    } ).ValueOr( Lumen::EKeys::Unknown );
}

} // namespace

/**
 * Public
 */

Lumen::TSpan<const Lumen::FPhysicalKeyRow> Lumen::GetPhysicalKeyTable () noexcept
{
    return PhysicalKeyRows;
}

/* */

Lumen::EKeys::Type Lumen::TranslateSetOneScanCode ( const UInt32 InScanCode, const Bool bInExtended ) noexcept
{
    /**
     * INFO: Set 1 scan codes are one byte; anything wider must not alias the extended prefix.
     */
    if ( InScanCode == 0U or InScanCode > 0xFFU )
    {
        return EKeys::Unknown;
    }

    const UInt32 Code = bInExtended ? ( InScanCode | ExtendedScanCodePrefix ) : InScanCode;
    return FindPhysicalKey( Code, &FPhysicalKeyRow::SetOne );
}

/* */

Lumen::EKeys::Type Lumen::TranslateUsbScancode ( const UInt32 InScancode ) noexcept
{
    return FindPhysicalKey( InScancode, &FPhysicalKeyRow::Usb );
}
