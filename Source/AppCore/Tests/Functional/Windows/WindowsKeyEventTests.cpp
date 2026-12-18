/**
 * @file WindowsKeyEventTests.cpp
 * @brief Win32 keyboard and character messages to neutral events, through a real hidden window.
 */

#include <Core/CoreDefinitions.hpp>
#include <Tests/UnitTest.hpp>

#if defined( LUMEN_PLATFORM_WINDOWS )

    #include <Generic/GenericApplicationMessageHandler.hpp>
    #include <Templates/Vector.hpp>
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

        void OnTextInput ( const UInt32 InCodePoint ) noexcept override
        {
            Text.push_back( InCodePoint );
        }

        FGenericKeyEvent Down;
        FGenericKeyEvent Up;
        TVector<UInt32> Text;
    };

    [[nodiscard]] HWND MakeHiddenWindow ( FWindowsApplication &InApplication )
    {
        const TSharedRef<FGenericWindowDescription> Description = MakeShared<FGenericWindowDescription>();
        Description->bIsVisible                                 = false;
        const TSharedRef<FGenericWindow> Window                 = InApplication.MakeWindow();
        InApplication.InitializeWindow( Window, Description, nullptr, false );

        return StaticCastSharedRef<FWindowsWindow>( Window )->GetOSWindowHandle();
    }

    LUMEN_TEST( WindowsApplicationMetrics, FactoryEnablesPerMonitorV2 )
    {
        const TSharedPtr<FGenericApplication> Application = FWindowsApplication::MakeWindowsApplication();
        LUMEN_CHECK_TRUE( Application.IsValid() );
        LUMEN_CHECK_TRUE(
            AreDpiAwarenessContextsEqual( GetThreadDpiAwarenessContext(), DPI_AWARENESS_CONTEXT_PER_MONITOR_AWARE_V2 ) );
        Application->Shutdown();
    }

    LUMEN_TEST( WindowsApplicationEvents, KeyMessagesCarryLayoutPhysicalKeyAndModifiers )
    {
        FWindowsApplication Application;
        const TSharedRef<FKeyRecordingHandler> Handler = MakeShared<FKeyRecordingHandler>();
        Application.SetMessageHandler( Handler );

        HWND Handle = MakeHiddenWindow( Application );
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

    LUMEN_TEST( WindowsWindowMetrics, ReportsPhysicalDrawableAndLogicalClientSize )
    {
        FWindowsApplication Application;
        const TSharedRef<FGenericWindowDescription> Description = MakeShared<FGenericWindowDescription>();
        Description->bIsVisible                                 = false;
        const TSharedRef<FGenericWindow> Window                 = Application.MakeWindow();
        Application.InitializeWindow( Window, Description, nullptr, false );

        const FGenericWindowMetrics Metrics = Window->GetMetrics();
        LUMEN_CHECK_TRUE( Metrics.ContentScale > 0.0F );
        LUMEN_CHECK_EQ( Metrics.DrawableSize.X, Window->GetWindowSize().X );
        LUMEN_CHECK_EQ( Metrics.DrawableSize.Y, Window->GetWindowSize().Y );
        LUMEN_CHECK_TRUE( Metrics.LogicalSize.X > 0 );
        LUMEN_CHECK_TRUE( Metrics.LogicalSize.Y > 0 );

        RECT ClientRect{};
        LUMEN_CHECK_TRUE( GetClientRect( StaticCastSharedRef<FWindowsWindow>( Window )->GetOSWindowHandle(), &ClientRect ) !=
                          FALSE );
        LUMEN_CHECK_EQ( Metrics.DrawableSize.X, static_cast<Int32>( ClientRect.right ) );
        LUMEN_CHECK_EQ( Metrics.DrawableSize.Y, static_cast<Int32>( ClientRect.bottom ) );
        Application.Shutdown();
    }

    LUMEN_TEST( WindowsApplicationEvents, CharacterMessagesBecomeCodePointsWhileTextInputIsEnabled )
    {
        FWindowsApplication Application;
        const TSharedRef<FKeyRecordingHandler> Handler = MakeShared<FKeyRecordingHandler>();
        Application.SetMessageHandler( Handler );

        HWND Handle = MakeHiddenWindow( Application );
        LUMEN_CHECK_TRUE( Handle != nullptr );

        const auto Type = [Handle] ( const UInt16 InCodeUnit ) noexcept
        {
            SendMessageW( Handle, WM_CHAR, InCodeUnit, 0 );
        };

        /** NOTE: Disabled by default. */
        Type( u'a' );
        LUMEN_CHECK_TRUE( Handler->Text.empty() );

        Application.SetTextInputEnabled( true );

        /** NOTE: Backspace, Enter, Escape and Ctrl+Backspace arrive as characters too: they stay key events only. */
        Type( 0x08U );
        Type( 0x0DU );
        Type( 0x1BU );
        Type( 0x7FU );
        LUMEN_CHECK_TRUE( Handler->Text.empty() );

        Type( u'a' );
        Type( 0x00B2U );
        Type( 0xD83DU );
        Type( 0xDE00U );
        LUMEN_CHECK_EQ( Handler->Text.size(), 3U );
        LUMEN_CHECK_EQ( Handler->Text[0], 0x61U );
        LUMEN_CHECK_EQ( Handler->Text[1], 0xB2U );
        LUMEN_CHECK_EQ( Handler->Text[2], 0x1F600U );

        Application.SetTextInputEnabled( false );
        Type( u'b' );
        LUMEN_CHECK_EQ( Handler->Text.size(), 3U );

        Application.Shutdown();
    }

} // namespace

} // namespace Lumen

#endif
