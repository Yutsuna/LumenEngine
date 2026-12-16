/**
 * @file WindowsKeyEventTests.cpp
 * @brief Win32 keyboard messages to neutral key events, through a real hidden window.
 */

#include <Core/CoreDefinitions.hpp>
#include <Tests/UnitTest.hpp>

#if defined( LUMEN_PLATFORM_WINDOWS )

    #include <Generic/GenericApplicationMessageHandler.hpp>
    #include <Windows/WindowsApplication.hpp>
    #include <Windows/WindowsWindow.hpp>

namespace Lumen
{

namespace
{

    class FKeyRecordingHandler final : public FGenericApplicationMessageHandler
    {
    public:

        void OnKeyDown ( const FGenericKeyEvent &InEvent ) noexcept override
        {
            Down = InEvent;
        }

        void OnKeyUp ( const FGenericKeyEvent &InEvent ) noexcept override
        {
            Up = InEvent;
        }

        FGenericKeyEvent Down;
        FGenericKeyEvent Up;
    };

    LUMEN_TEST( WindowsApplicationEvents, KeyMessagesCarryLayoutPhysicalKeyAndModifiers )
    {
        FWindowsApplication Application;
        const TSharedRef<FKeyRecordingHandler> Handler = MakeShared<FKeyRecordingHandler>();
        Application.SetMessageHandler( Handler );

        const TSharedRef<FGenericWindowDescription> Description = MakeShared<FGenericWindowDescription>();
        Description->bIsVisible                                 = false;
        const TSharedRef<FGenericWindow> Window                 = Application.MakeWindow();
        Application.InitializeWindow( Window, Description, nullptr, false );

        HWND Handle = StaticCastSharedRef<FWindowsWindow>( Window )->GetOSWindowHandle();
        LUMEN_CHECK_TRUE( Handle != nullptr );

        /**
         * INFO: The thread keyboard state drives GetKeyState, so modifiers are deterministic.
         */
        BYTE KeyboardState[256] = {};
        KeyboardState[VK_SHIFT] = 0x80U;
        LUMEN_CHECK_TRUE( SetKeyboardState( KeyboardState ) != FALSE );

        /**
         * INFO: The AZERTY "²" key: virtual key OEM_7, scan code 0x29, repeated (lParam bit 30).
         */
        const LPARAM Pressed = static_cast<LPARAM>( ( 0x29U << 16U ) | ( 1U << 30U ) | 1U );
        SendMessageW( Handle, WM_KEYDOWN, VK_OEM_7, Pressed );

        KeyboardState[VK_SHIFT] = 0U;
        LUMEN_CHECK_TRUE( SetKeyboardState( KeyboardState ) != FALSE );
        SendMessageW( Handle, WM_KEYUP, VK_OEM_7, Pressed );

        LUMEN_CHECK_EQ( Handler->Down.Key, EKeys::Apostrophe );
        LUMEN_CHECK_EQ( Handler->Down.PhysicalKey, EKeys::GraveAccent );
        LUMEN_CHECK_TRUE( Handler->Down.Modifiers == EModifierKey::Shift );
        LUMEN_CHECK_TRUE( Handler->Down.bIsRepeated );
        LUMEN_CHECK_EQ( Handler->Up.PhysicalKey, EKeys::GraveAccent );
        LUMEN_CHECK_TRUE( Handler->Up.Modifiers == EModifierKey::None );
        LUMEN_CHECK_FALSE( Handler->Up.bIsRepeated );

        Application.Shutdown();
    }

} // namespace

} // namespace Lumen

#endif
