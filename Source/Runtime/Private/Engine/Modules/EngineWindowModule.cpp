/**
 * @file EngineWindowModule.cpp
 * @brief Native window ownership behind Window service topics.
 */

#include <Engine/Modules/EngineWindowModule.hpp>

#include <Generic/GenericWindow.hpp>
#include <Logging/Logger.hpp>
#include <Logging/LoggingCategory.hpp>
#include <String/String.hpp>

/**
 * Private
 */

namespace
{

const Lumen::FLogCategory LogRuntimeWindow( "RuntimeWindow" );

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

Lumen::Runtime::TRuntimeResult<void> Lumen::Runtime::FEngineWindowModule::OnStartImpl () noexcept
{
    Advertise( Topics::Window::State );
    Advertise( Topics::Window::Extent );
    Advertise( Topics::Window::Metrics );
    Respond( Topics::Window::SetTitle, this, &FEngineWindowModule::OnSetTitle );
    Subscribe( Topics::NativeWindow::MetricsChanged, this, &FEngineWindowModule::OnNativeWindowMetricsChanged );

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

void Lumen::Runtime::FEngineWindowModule::OnStopImpl () noexcept
{
    Withdraw( Topics::Window::State );
    Withdraw( Topics::Window::Extent );
    Withdraw( Topics::Window::Metrics );

    if ( Window.IsValid() )
    {
        Window->Destroy();
        Window.Reset();
    }
}

/* */

void Lumen::Runtime::FEngineWindowModule::OnNativeWindowMetricsChanged ( const FGenericWindow *const &InWindow ) noexcept
{
    if ( InWindow == Window.Get() )
    {
        PublishState();
    }
}

/* */

void Lumen::Runtime::FEngineWindowModule::OnSetTitle ( const FBusRequestContext &, const FStringView &InTitle ) noexcept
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
            const FGenericWindowMetrics Metrics = Window->GetMetrics();
            Publish( Topics::Window::State, *Handles );
            Publish( Topics::Window::Extent, MakeWindowExtent( Handles->Width, Handles->Height ) );
            Publish( Topics::Window::Metrics, Metrics );
            LUMEN_LOG_VERBOSE( LogRuntimeWindow, "Window metrics: logical={}x{}, drawable={}x{}, content scale={}.",
                               Metrics.LogicalSize.X, Metrics.LogicalSize.Y, Metrics.DrawableSize.X, Metrics.DrawableSize.Y,
                               Metrics.ContentScale );
        }
    }
}
