/**
 * @file GenericApplicationInput.hpp
 * @brief Declaration of the FGenericApplicationInput struct for generic application input handling.
 */

#pragma once

#include <Core/CoreDefinitions.hpp>
#include <Core/CoreTypes.hpp>
#include <Core/EnumFlags.hpp>

namespace Lumen
{

namespace EMouseButton
{

    /**
     * @enum EMouseButton::Type
     * @brief Enumeration of mouse button types.
     */
    enum Type : UInt8 /** NOLINT(performance-enum-size) */
    {
        Left    = 0,
        Middle  = 1,
        Right   = 2,
        Button4 = 3,
        Button5 = 4,
        Invalid = 255,
    };

} // namespace EMouseButton

/**
 * @enum EModifierKey
 * @brief Modifier state sampled when a key event is produced (bitmask).
 */
enum class EModifierKey : UInt8
{
    None    = 0U,
    Shift   = 1U << 0U,
    Control = 1U << 1U,
    Alt     = 1U << 2U,
    Super   = 1U << 3U,
};

LUMEN_ENUM_FLAGS( EModifierKey )

namespace EKeys
{

    /**
     * @enum EKeys::Type
     * @brief Enumeration of keyboard key types.
     */
    enum Type : UInt32 /** NOLINT(performance-enum-size) */
    {
        Unknown = 0,
        A,
        B,
        C,
        D,
        E,
        F,
        G,
        H,
        I,
        J,
        K,
        L,
        M,
        N,
        O,
        P,
        Q,
        R,
        S,
        T,
        U,
        V,
        W,
        X,
        Y,
        Z,
        Num0,
        Num1,
        Num2,
        Num3,
        Num4,
        Num5,
        Num6,
        Num7,
        Num8,
        Num9,
        Escape,
        Enter,
        Spacebar,
        Backspace,
        Tab,
        Shift,
        Control,
        Alt,
        Up,
        Down,
        Left,
        Right,
        F1,
        F2,
        F3,
        F4,
        F5,
        F6,
        F7,
        F8,
        F9,
        F10,
        F11,
        F12,

        /** Punctuation & Symbols */
        Exclamation,
        DoubleApostrophe,
        Hash,
        Dollar,
        Percent,
        Ampersand,
        Apostrophe,
        LeftParenthesis,
        RightParenthesis,
        Asterisk,
        Plus,
        Comma,
        Minus,
        Period,
        Slash,
        Colon,
        Semicolon,
        Less,
        Equals,
        Greater,
        Question,
        At,
        LeftBracket,
        Backslash,
        RightBracket,
        Caret,
        Underscore,
        GraveAccent,
        LeftBrace,
        Pipe,
        RightBrace,
        Tilde,

        /** Editing & Navigation */
        Delete,
        PlusMinus,
        CapsLock,
        PrintScreen,
        ScrollLock,
        Pause,
        Insert,
        Home,
        PageUp,
        End,
        PageDown,
        NumLock,

        /** Numpad */
        NumPadDivide,
        NumPadMultiply,
        NumPadMinus,
        NumPadPlus,
        NumPadEnter,
        NumPad1,
        NumPad2,
        NumPad3,
        NumPad4,
        NumPad5,
        NumPad6,
        NumPad7,
        NumPad8,
        NumPad9,
        NumPad0,
        NumPadPeriod,
        NumPadEquals,
        NumPadComma,
        NumPadEqualsAs400,
        NumPad00,
        NumPad000,
        NumPadLeftParenthesis,
        NumPadRightParenthesis,
        NumPadLeftBrace,
        NumPadRightBrace,
        NumPadTab,
        NumPadBackspace,
        NumPadA,
        NumPadB,
        NumPadC,
        NumPadD,
        NumPadE,
        NumPadF,
        NumPadXor,
        NumPadPower,
        NumPadPercent,
        NumPadLess,
        NumPadGreater,
        NumPadAmpersand,
        NumPadDoubleAmpersand,
        NumPadVerticalBar,
        NumPadDoubleVerticalBar,
        NumPadColon,
        NumPadHash,
        NumPadSpace,
        NumPadAt,
        NumPadExclamation,
        NumPadMemStore,
        NumPadMemRecall,
        NumPadMemClear,
        NumPadMemAdd,
        NumPadMemSubtract,
        NumPadMemMultiply,
        NumPadMemDivide,
        NumPadPlusMinus,
        NumPadClear,
        NumPadClearEntry,
        NumPadBinary,
        NumPadOctal,
        NumPadDecimal,
        NumPadHexadecimal,

        /** Function Keys 13-24 */
        F13,
        F14,
        F15,
        F16,
        F17,
        F18,
        F19,
        F20,
        F21,
        F22,
        F23,
        F24,

        /** Modifiers */
        LeftControl,
        LeftShift,
        LeftAlt,
        LeftGui,
        RightControl,
        RightShift,
        RightAlt,
        RightGui,
        LeftMeta,
        RightMeta,
        LeftHyper,
        RightHyper,
        Level5Shift,

        /** Application / Multimedia / System */
        Application,
        Power,
        Execute,
        Help,
        Menu,
        Select,
        Stop,
        Again,
        Undo,
        Cut,
        Copy,
        Paste,
        Find,
        Mute,
        VolumeUp,
        VolumeDown,
        AltErase,
        SysReq,
        Cancel,
        Clear,
        Prior,
        Return2,
        Separator,
        Out,
        Oper,
        ClearAgain,
        CrSel,
        ExSel,
        ThousandsSeparator,
        DecimalSeparator,
        CurrencyUnit,
        CurrencySubUnit,

        Mode,
        Sleep,
        Wake,
        ChannelIncrement,
        ChannelDecrement,
        MediaPlay,
        MediaPause,
        MediaRecord,
        MediaFastForward,
        MediaRewind,
        MediaNextTrack,
        MediaPreviousTrack,
        MediaStop,
        MediaEject,
        MediaPlayPause,
        MediaSelect,

        AcNew,
        AcOpen,
        AcClose,
        AcExit,
        AcSave,
        AcPrint,
        AcProperties,
        AcSearch,
        AcHome,
        AcBack,
        AcForward,
        AcStop,
        AcRefresh,
        AcBookmarks,

        SoftLeft,
        SoftRight,
        Call,
        EndCall,
        LeftTab,
        MultiKeyCompose,
    };

} // namespace EKeys

/**
 * @struct FGenericKeyEvent
 * @brief One keyboard transition: layout key, physical (US-QWERTY position) key and modifiers.
 */
struct FGenericKeyEvent final
{
    EKeys::Type Key         = EKeys::Unknown; /**< Follows the active keyboard layout. */
    EKeys::Type PhysicalKey = EKeys::Unknown; /**< Layout-independent: names the key's US-QWERTY position. */
    EModifierKey Modifiers  = EModifierKey::None;
    Bool bIsRepeated        = false;
};

} // namespace Lumen
