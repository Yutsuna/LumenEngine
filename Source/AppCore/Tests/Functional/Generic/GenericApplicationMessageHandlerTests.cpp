/**
 * @file GenericApplicationMessageHandlerTests.cpp
 * @brief Functional coverage for SDL input and window event translation.
 */

#include <Generic/GenericApplicationMessageHandler.hpp>
#include <Generic/GenericWindow.hpp>
#include <Linux/LinuxApplication.hpp>
#include <Linux/LinuxWindow.hpp>
#include <Templates/Vector.hpp>
#include <Tests/UnitTest.hpp>

namespace Lumen
{

namespace
{

    class FRecordingMessageHandler final : public FGenericApplicationMessageHandler
    {
    public:

        void OnMouseMove ( const Int32 InX, const Int32 InY ) noexcept override
        {
            MouseX = InX;
            MouseY = InY;
        }

        void OnMouseWheel ( const Int32 InDelta ) noexcept override
        {
            WheelDelta = InDelta;
        }

        void OnMouseDoubleClick ( const EMouseButton::Type InMouseButton ) noexcept override
        {
            DoubleClickButton = InMouseButton;
            ++DoubleClickCount;
        }

        void OnWindowResized ( const TSharedRef<FGenericWindow> &InWindow ) noexcept override
        {
            ResizedSize = InWindow->GetWindowSize();
            ++ResizeCount;
        }

        void OnWindowMetricsChanged ( const TSharedRef<FGenericWindow> &InWindow ) noexcept override
        {
            Metrics = InWindow->GetMetrics();
            ++MetricsChangeCount;
        }

        void OnKeyDown ( const FGenericKeyEvent &InEvent ) noexcept override
        {
            KeyDown = InEvent;
        }

        void OnTextInput ( const UInt32 InCodePoint ) noexcept override
        {
            Text.push_back( InCodePoint );
        }

        FGenericKeyEvent KeyDown;
        TVector<UInt32> Text;
        Int32 MouseX                         = 0;
        Int32 MouseY                         = 0;
        Int32 WheelDelta                     = 0;
        Int32 DoubleClickCount               = 0;
        Int32 ResizeCount                    = 0;
        Int32 MetricsChangeCount             = 0;
        EMouseButton::Type DoubleClickButton = EMouseButton::Invalid;
        Maths::FVec2i ResizedSize            = Maths::FVec2i( 0, 0 );
        FGenericWindowMetrics Metrics;
    };

    LUMEN_TEST( GenericWindowDescription, DefaultsToNoGraphicsApi )
    {
        const FGenericWindowDescription Description;
        LUMEN_CHECK_EQ( Description.GraphicsApi, EWindowGraphicsApi::None );
    }

    LUMEN_TEST( GenericWindowMetrics, DefaultsToUnitContentScale )
    {
        const FGenericWindow Window;
        const FGenericWindowMetrics Metrics = Window.GetMetrics();
        LUMEN_CHECK_EQ( Metrics.LogicalSize.X, 0 );
        LUMEN_CHECK_EQ( Metrics.LogicalSize.Y, 0 );
        LUMEN_CHECK_EQ( Metrics.DrawableSize.X, 0 );
        LUMEN_CHECK_EQ( Metrics.DrawableSize.Y, 0 );
        LUMEN_CHECK_EQ( Metrics.ContentScale, 1.0F );
    }

#if defined( LUMEN_PLATFORM_LINUX )
    LUMEN_TEST( LinuxApplicationEvents, RoutesMouseAndPixelResize )
    {
        if ( not FLinuxBackend::InitializeSDL() )
        {
            return;
        }

        FLinuxApplication Application;
        const TSharedRef<FRecordingMessageHandler> Handler = MakeShared<FRecordingMessageHandler>();
        Application.SetMessageHandler( Handler );

        const TSharedRef<FGenericWindowDescription> Description = MakeShared<FGenericWindowDescription>();
        Description->bIsVisible                                 = false;
        Description->GraphicsApi                                = EWindowGraphicsApi::OpenGL;
        const TSharedRef<FGenericWindow> Window                 = Application.MakeWindow();
        Application.InitializeWindow( Window, Description, nullptr, false );
        if ( StaticCastSharedRef<FLinuxWindow>( Window )->GetOSWindowHandle() == nullptr )
        {
            Application.Shutdown();
            FLinuxBackend::ShutdownSDL();
            return;
        }

        SDL_Event Event{};
        Event.type         = SDL_EVENT_KEY_DOWN;
        Event.key.windowID = StaticCastSharedRef<FLinuxWindow>( Window )->GetOSWindowID();
        Event.key.scancode = SDL_SCANCODE_GRAVE;
        Event.key.key      = SDLK_APOSTROPHE;
        Event.key.mod      = SDL_KMOD_LSHIFT;
        Application.AddPendingEvent( Event );
        LUMEN_CHECK_EQ( Handler->KeyDown.Key, EKeys::Apostrophe );
        LUMEN_CHECK_EQ( Handler->KeyDown.PhysicalKey, EKeys::GraveAccent );
        LUMEN_CHECK_TRUE( Handler->KeyDown.Modifiers == EModifierKey::Shift );

        Application.SetTextInputEnabled( true );
        Event               = SDL_Event{};
        Event.type          = SDL_EVENT_TEXT_INPUT;
        Event.text.windowID = StaticCastSharedRef<FLinuxWindow>( Window )->GetOSWindowID();
        Event.text.text     = "\xC2\xB2\xF0\x9F\x98\x80";
        Application.AddPendingEvent( Event );
        LUMEN_CHECK_EQ( Handler->Text.size(), 2U );
        LUMEN_CHECK_EQ( Handler->Text[0], 0xB2U );
        LUMEN_CHECK_EQ( Handler->Text[1], 0x1F600U );

        Event                 = SDL_Event{};
        Event.type            = SDL_EVENT_MOUSE_MOTION;
        Event.motion.windowID = StaticCastSharedRef<FLinuxWindow>( Window )->GetOSWindowID();
        Event.motion.x        = 17.0F;
        Event.motion.y        = 29.0F;
        Application.AddPendingEvent( Event );
        LUMEN_CHECK_EQ( Handler->MouseX, 17 );
        LUMEN_CHECK_EQ( Handler->MouseY, 29 );

        Event                 = SDL_Event{};
        Event.type            = SDL_EVENT_MOUSE_BUTTON_DOWN;
        Event.button.windowID = StaticCastSharedRef<FLinuxWindow>( Window )->GetOSWindowID();
        Event.button.button   = SDL_BUTTON_LEFT;
        Event.button.clicks   = 2U;
        Application.AddPendingEvent( Event );
        LUMEN_CHECK_EQ( Handler->DoubleClickCount, 1 );
        LUMEN_CHECK_EQ( Handler->DoubleClickButton, EMouseButton::Left );

        Event                = SDL_Event{};
        Event.type           = SDL_EVENT_MOUSE_WHEEL;
        Event.wheel.windowID = StaticCastSharedRef<FLinuxWindow>( Window )->GetOSWindowID();
        Event.wheel.y        = -1.0F;
        Application.AddPendingEvent( Event );
        LUMEN_CHECK_EQ( Handler->WheelDelta, -100 );

        Event                 = SDL_Event{};
        Event.type            = SDL_EVENT_WINDOW_PIXEL_SIZE_CHANGED;
        Event.window.windowID = StaticCastSharedRef<FLinuxWindow>( Window )->GetOSWindowID();
        Application.AddPendingEvent( Event );
        LUMEN_CHECK_EQ( Handler->ResizeCount, 1 );
        LUMEN_CHECK_EQ( Handler->MetricsChangeCount, 1 );
        LUMEN_CHECK_EQ( Handler->ResizedSize.X, Description->Size.X );
        LUMEN_CHECK_EQ( Handler->ResizedSize.Y, Description->Size.Y );
        LUMEN_CHECK_EQ( Handler->Metrics.DrawableSize.X, Handler->ResizedSize.X );
        LUMEN_CHECK_EQ( Handler->Metrics.DrawableSize.Y, Handler->ResizedSize.Y );
        LUMEN_CHECK_TRUE( Handler->Metrics.ContentScale > 0.0F );

        Event                 = SDL_Event{};
        Event.type            = SDL_EVENT_WINDOW_DISPLAY_SCALE_CHANGED;
        Event.window.windowID = StaticCastSharedRef<FLinuxWindow>( Window )->GetOSWindowID();
        Application.AddPendingEvent( Event );
        LUMEN_CHECK_EQ( Handler->MetricsChangeCount, 2 );

        Application.Shutdown();
        FLinuxBackend::ShutdownSDL();
    }
#endif

} // namespace

} // namespace Lumen
