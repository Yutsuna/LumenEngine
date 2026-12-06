/**
 * @file EngineWindowModule.cpp
 * @brief Native window ownership behind Window service topics.
 */

#include <Engine/Modules/EngineWindowModule.hpp>

#include <Generic/GenericWindow.hpp>
#include <String/String.hpp>

/**
 * Private
 */

namespace
{

Lumen::EWindowGraphicsApi ToWindowGraphicsApi ( const Lumen::ERendererBackend InBackend ) noexcept
{
    switch ( InBackend )
    {
    case Lumen::ERendererBackend::Vulkan:
        return Lumen::EWindowGraphicsApi::Vulkan;
    case Lumen::ERendererBackend::Auto:
    case Lumen::ERendererBackend::OpenGL:
        return Lumen::EWindowGraphicsApi::OpenGL;
    case Lumen::ERendererBackend::Null:
    default:
        return Lumen::EWindowGraphicsApi::None;
    }
}

} // namespace

/**
 * Public
 */

Lumen::Runtime::FEngineWindowModule::FEngineWindowModule ( FEngineBus &InBus, const FEngineConfig &InConfig ) noexcept
    : FEngineModule( InBus, "Window" ), Config( InConfig )
{
    /* */
}

/* */

Lumen::Runtime::FEngineWindowModule::~FEngineWindowModule () noexcept
{
    OnStop();
}

/* */

Lumen::Bool Lumen::Runtime::FEngineWindowModule::IsEnabled ( const FEngineConfig &InConfig ) noexcept
{
    return not InConfig.RuntimeConfig.bHeadless;
}

/* */

Lumen::Runtime::TRuntimeResult<void> Lumen::Runtime::FEngineWindowModule::OnStart () noexcept
{
    Advertise( Topics::Window::State );
    Respond( Topics::Window::SetTitle, this, &FEngineWindowModule::OnSetTitle );
    Subscribe<&FEngineWindowModule::OnNativeWindowResized>( Topics::NativeWindow::Resized, this );

    /**
     * INFO: Creates a shared reference to the window description and sets its properties from the engine config.
     */

    TSharedRef<FGenericWindowDescription> Description = MakeShared<FGenericWindowDescription>();
    Description->Title                                = Config.WindowConfig.Title;
    Description->Position                             = Maths::FVec2i( Config.WindowConfig.PosX, Config.WindowConfig.PosY );
    Description->Size         = Maths::FVec2i( static_cast<Int32>( Config.RenderingConfig.WindowWidth ),
                                               static_cast<Int32>( Config.RenderingConfig.WindowHeight ) );
    Description->GraphicsApi  = ToWindowGraphicsApi( Config.RenderingConfig.Backend );
    Description->WindowMode   = Config.RenderingConfig.bFullscreen ? EWindowMode::Fullscreen : EWindowMode::Windowed;
    Description->bIsResizable = Config.WindowConfig.bResizable;

    /**
     * INFO: Requests the native window to be created using the description.
     */

    TExpected<TSharedPtr<FGenericWindow>, EBusError> NativeWindow = Request( Topics::NativeWindow::Create, Description );
    if ( not NativeWindow ) [[unlikely]]
    {
        return RuntimeFailure( ERuntimeStage::Init, ERuntimeErrorCode::ServiceUnavailable,
                               "The native application did not accept the window creation request." );
    }

    if ( not NativeWindow->IsValid() ) [[unlikely]]
    {
        return RuntimeFailure( ERuntimeStage::Init, ERuntimeErrorCode::WindowCreationFailed,
                               "The native window could not be initialized." );
    }

    /**
     * INFO: Moves the native window into the window member variable and publishes the initial state.
     */

    Window = std::move( *NativeWindow );
    PublishState();
    return {};
}

/* */

void Lumen::Runtime::FEngineWindowModule::OnStop () noexcept
{
    Withdraw( Topics::Window::State );
    FEngineModule::OnStop();

    if ( Window.IsValid() )
    {
        Window->Destroy();
        Window.Reset();
    }
}

/* */

void Lumen::Runtime::FEngineWindowModule::OnNativeWindowResized ( const FGenericWindow *const &InWindow ) noexcept
{
    if ( InWindow == Window.Get() )
    {
        PublishState();
    }
}

/* */

void Lumen::Runtime::FEngineWindowModule::OnSetTitle ( const FStringView &InTitle ) noexcept
{
    if ( Window.IsValid() ) [[likely]]
    {
        const FString TerminatedTitle( InTitle );
        Window->SetWindowTitle( TerminatedTitle.c_str() );
    }
}

/* */

void Lumen::Runtime::FEngineWindowModule::PublishState () noexcept
{
    if ( Window.IsValid() )
    {
        const TOptional<FNativeWindowHandles> Handles = Window->GetNativeHandles();
        if ( Handles.HasValue() )
        {
            Publish( Topics::Window::State, *Handles );
        }
    }
}
