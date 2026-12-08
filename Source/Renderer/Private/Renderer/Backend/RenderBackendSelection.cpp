/**
 * @file RenderBackendSelection.cpp
 * @brief Keeps composition-root backend setup behind the renderer boundary.
 */

#include <Renderer/Backend/RenderBackendSelection.hpp>

#include <Renderer/Execution/RenderErrorConversion.hpp>
#include <Templates/Unexpected.hpp>

#include <RHI/Device/IRHIDevice.hpp>
#include <RHI/Module/RHIAdapterInfo.hpp>
#include <RHI/Types/RHICapabilities.hpp>

#include <RHIOpenGL/RHIOpenGLModule.hpp>
#include <RHIOpenGL/RHIOpenGLSurfaceBridge.hpp>

/**
 * Private
 */

namespace
{

Lumen::TOptional<Lumen::RHIOpenGL::EOpenGLNativeWindowSystem>
ToOpenGLWindowSystem ( const Lumen::ENativeWindowSystem InWindowSystem ) noexcept
{
    using EGLWindowSystem = Lumen::RHIOpenGL::EOpenGLNativeWindowSystem;

    switch ( InWindowSystem )
    {
    case Lumen::ENativeWindowSystem::Win32:
        return Lumen::TOptional<EGLWindowSystem>( EGLWindowSystem::Win32 );
    case Lumen::ENativeWindowSystem::X11:
        return Lumen::TOptional<EGLWindowSystem>( EGLWindowSystem::X11 );
    case Lumen::ENativeWindowSystem::Wayland:
        return Lumen::TOptional<EGLWindowSystem>( EGLWindowSystem::Wayland );
    case Lumen::ENativeWindowSystem::Unknown:
    default:
        return {};
    }
}

} // namespace

/**
 * Public
 */

Lumen::TExpected<Lumen::FSelectedRenderBackend, Lumen::FRendererError>
Lumen::SelectRenderBackend ( const FRendererDesc &InDesc,
                             const RHI::FRHIExtent3D &InExtent,
                             TOptional<TSharedRef<RHI::IRHIDevice>> InInjectedDevice ) noexcept
{
    using namespace Lumen;

    FSelectedRenderBackend Selected;

    if ( InInjectedDevice )
    {
        Selected.Device.Emplace( *InInjectedDevice );
        Selected.AdapterName = ( *InInjectedDevice )->GetDebugName();
        return Selected;
    }

    if ( InDesc.Backend != ERendererBackend::Auto and InDesc.Backend != ERendererBackend::OpenGL )
    {
        return RendererFailure( ERendererError::CapabilityUnsupported, "Only the OpenGL backend (or Auto) is supported." );
    }

    TOptional<RHIOpenGL::FOpenGLNativeWindowDesc> NativeWindow;
    if ( InDesc.NativeWindow.HasValue() )
    {
        const FNativeWindowHandles &Handles = *InDesc.NativeWindow;
        const TOptional WindowSystem        = ToOpenGLWindowSystem( Handles.WindowSystem );
        if ( not WindowSystem or Handles.NativeWindow == 0U )
        {
            return RendererFailure( ERendererError::InvalidDesc,
                                    "Native window handles are incomplete or the window system is unsupported." );
        }
        NativeWindow.Emplace( RHIOpenGL::FOpenGLNativeWindowDesc{
            .WindowSystem           = *WindowSystem,
            .NativeWindow           = Handles.NativeWindow,
            .NativeDisplay          = Handles.NativeDisplay,
            .NativeWindowAttachment = Handles.NativeWindowAttachment,
            .Extent                 = InExtent,
        } );
    }

    TExpected ModuleResult =
        NativeWindow ? RHIOpenGL::CreateRHIOpenGLModule( *NativeWindow ) : RHIOpenGL::CreateRHIOpenGLModule();
    if ( not ModuleResult ) [[unlikely]]
    {
        return Internal::PropagateError( std::move( ModuleResult ).Error().WithContext( "CreateRHIOpenGLModule" ) );
    }
    Selected.Module = *ModuleResult;

    TExpected Adapters = Selected.Module->EnumerateAdapters();
    if ( not Adapters ) [[unlikely]]
    {
        return Internal::PropagateError( std::move( Adapters ).Error().WithContext( "EnumerateAdapters" ) );
    }
    if ( Adapters->empty() ) [[unlikely]]
    {
        return RendererFailure( ERendererError::RHICreationFailed, "Adapter enumeration returned no adapters." );
    }

    const RHI::FRHIAdapterInfo *Chosen = nullptr;
    for ( const RHI::FRHIAdapterInfo &Adapter : *Adapters )
    {
        if ( Chosen == nullptr or
             ( Chosen->Type == RHI::ERHIAdapterType::Software and Adapter.Type != RHI::ERHIAdapterType::Software ) )
        {
            Chosen = &Adapter;
        }
    }
    Selected.bSoftwareAdapter = Chosen->Type == RHI::ERHIAdapterType::Software;
    Selected.AdapterName      = Chosen->Name;

    RHI::FRHIDeviceDesc DeviceDesc;
    DeviceDesc.AdapterId.Emplace( Chosen->AdapterId );
    DeviceDesc.RequiredCapabilities.Features =
        RHI::ERHICapabilityFlags::DynamicRendering | RHI::ERHICapabilityFlags::TimelineSemaphores;
    if ( InDesc.NativeWindow.HasValue() )
    {
        DeviceDesc.RequiredCapabilities.Features |= RHI::ERHICapabilityFlags::Presentation;
    }
    TExpected DeviceResult = Selected.Module->CreateDevice( DeviceDesc );
    if ( not DeviceResult ) [[unlikely]]
    {
        return Internal::PropagateError( std::move( DeviceResult ).Error().WithContext( "CreateDevice" ) );
    }
    Selected.Device.Emplace( *DeviceResult );

    if ( InDesc.NativeWindow.HasValue() )
    {
        TExpected BridgeResult = RHIOpenGL::CreateRHIOpenGLSurfaceBridge( *NativeWindow );
        if ( not BridgeResult ) [[unlikely]]
        {
            return Internal::PropagateError( std::move( BridgeResult ).Error().WithContext( "CreateRHIOpenGLSurfaceBridge" ) );
        }

        RHI::FRHISwapchainDesc SwapchainDesc;
        SwapchainDesc.Surface = {
            .Type             = RHI::ERHISurfaceType::Window,
            .NativeWindow     = InDesc.NativeWindow->NativeWindow,
            .NativeDisplay    = InDesc.NativeWindow->NativeDisplay,
            .bRequiresDisplay = InDesc.NativeWindow->NativeDisplay != 0U,
            .Bridge           = *BridgeResult,
            .InitialExtent    = InExtent,
        };
        SwapchainDesc.Format      = RHI::ERHIFormat::RGBA8Unorm;
        SwapchainDesc.Extent      = InExtent;
        SwapchainDesc.ImageCount  = 3U;
        TExpected SwapchainResult = ( *Selected.Device )->CreateSwapchain( SwapchainDesc );
        if ( not SwapchainResult ) [[unlikely]]
        {
            return Internal::PropagateError( std::move( SwapchainResult ).Error().WithContext( "CreateSwapchain" ) );
        }
        Selected.Swapchain = *SwapchainResult;
    }

    return Selected;
}
