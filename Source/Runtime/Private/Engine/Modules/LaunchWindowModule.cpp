/**
 * @file LaunchWindowModule.cpp
 * @brief Native window ownership behind IWindowService.
 */

#include <Engine/Modules/LaunchWindowModule.hpp>

#include <Generic/GenericApplication.hpp>
#include <Generic/GenericWindow.hpp>
#include <Generic/GenericWindowDescription.hpp>
#include <String/String.hpp>

LUMEN_REGISTER_MODULE( Lumen::Launch::FLaunchWindowModule )

Lumen::Bool Lumen::Launch::FLaunchWindowModule::IsEnabled ( const FLaunchEngineConfig &InConfig ) noexcept
{
    return not InConfig.bHeadless;
}

Lumen::Launch::TLaunchResult<void> Lumen::Launch::FLaunchWindowModule::Initialize () noexcept
{
    const TSharedPtr<FGenericApplication> &Application = Deps.Application->Application;
    if ( not Application.IsValid() )
    {
        return LaunchFailure( ELaunchStage::Init, ELaunchErrorCode::ModuleCreationFailed,
                              "Application module holds an invalid application instance" );
    }

    const TSharedRef<FGenericWindow> NativeWindow           = Application->MakeWindow();
    const TSharedRef<FGenericWindowDescription> Description = MakeShared<FGenericWindowDescription>();
    Description->GraphicsApi                                = EWindowGraphicsApi::OpenGL;
    Application->InitializeWindow( NativeWindow, Description, nullptr, true );
    Window                  = TSharedPtr<FGenericWindow>( NativeWindow );
    WindowEventSubscription = Deps.Application->RegisterWindowEventSink( *this );
    return {};
}

Lumen::Launch::FLaunchWindowModule::~FLaunchWindowModule () noexcept
{
    WindowEventSubscription.Reset();
    Window.Reset();
}

Lumen::Maths::FVec2i Lumen::Launch::FLaunchWindowModule::GetExtent () const noexcept
{
    return Window.IsValid() ? Window->GetWindowSize() : Maths::FVec2i{};
}

Lumen::TOptional<Lumen::FNativeWindowHandles> Lumen::Launch::FLaunchWindowModule::GetNativeHandles () const noexcept
{
    return Window.IsValid() ? Window->GetNativeHandles() : TOptional<FNativeWindowHandles>{};
}

void Lumen::Launch::FLaunchWindowModule::SetTitle ( const FStringView InTitle ) noexcept
{
    if ( Window.IsValid() )
    {
        const FString TerminatedTitle( InTitle );
        Window->SetWindowTitle( TerminatedTitle.c_str() );
    }
}

Lumen::Launch::IWindowService::FResizeEvent &Lumen::Launch::FLaunchWindowModule::OnResized () noexcept
{
    return Resized;
}

void Lumen::Launch::FLaunchWindowModule::OnWindowResized ( const FGenericWindow &InWindow ) noexcept
{
    const Maths::FVec2i Size = InWindow.GetWindowSize();
    if ( Size.X > 0 and Size.Y > 0 )
    {
        Resized.Broadcast( Size );
    }
}
