/**
 * @file EngineWindowModule.cpp
 * @brief Implementation of Engine Window Module.
 */

#include <Engine/Modules/EngineWindowModule.hpp>

/**
 * Public
 */

Lumen::Runtime::FEngineWindowModule::FEngineWindowModule ( FEngineBus &InBus,
                                                           const Launch::FLaunchEngineConfig &InConfig ) noexcept
    : FEngineModule( InBus, "Window" ), Config( &InConfig )
{
    /* */
}

Lumen::Runtime::FEngineWindowModule::~FEngineWindowModule () noexcept
{
    OnStop();
}

/* */

Lumen::Runtime::TRuntimeResult<void> Lumen::Runtime::FEngineWindowModule::OnStart () noexcept
{
    /** INFO: Advertise the window state topic. */
    Advertise( Topics::Window::State );

    /** INFO: Respond to the set title topic. */
    Respond( Topics::Window::SetTitle, this, &FEngineWindowModule::OnSetTitle );

    /** INFO: Subscribe to the native window resized topic. */
    Subscribe( Topics::NativeWindow::Resized, this, &FEngineWindowModule::OnNativeWindowResized );

    FNativeWindowDesc WindowDesc = {
        .Title  = Config->WindowTitle,
        .Extent = Config->WindowExtent,
    };

    LUMEN_EXPECT( NativeWindow, Request( Topics::NativeWindow::Create, std::move( WindowDesc ) ) );

    Window = std::move( NativeWindow );

    /** INFO: Publish the initial window state. */
    PublishState();
    return {};
}

/* */

void Lumen::Runtime::FEngineWindowModule::OnStop () noexcept
{
    Withdraw( Topics::Window::State );
    Window.reset();
    FEngineModule::OnStop();
}

/**
 * Static
 */

Lumen::Bool Lumen::Runtime::FEngineWindowModule::IsEnabled ( const Launch::FLaunchEngineConfig &InConfig ) noexcept
{
    return not InConfig.bHeadless;
}

/**
 * Private
 */

void Lumen::Runtime::FEngineWindowModule::OnNativeWindowResized ( const FNativeWindowResized &InEvent ) noexcept
{
    if ( InEvent.Window != Window.Get() )
    {
        return;
    }
    PublishState();
}

void Lumen::Runtime::FEngineWindowModule::OnSetTitle ( const FStringView &InTitle ) noexcept
{
    if ( Window.IsValid() ) [[likely]]
    {
        Window->SetTitle( InTitle );
    }
}
