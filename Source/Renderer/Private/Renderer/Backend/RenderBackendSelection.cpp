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

#include <Algo/Find.hpp>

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

/* */

Lumen::TExpected<Lumen::TOptional<Lumen::RHIOpenGL::FOpenGLNativeWindowDesc>, Lumen::FRendererError>
MakeNativeWindowDesc ( const Lumen::FRendererDesc &InDesc, const Lumen::RHI::FRHIExtent3D &InExtent ) noexcept
{
    if ( not InDesc.NativeWindow.HasValue() )
    {
        return Lumen::TOptional<Lumen::RHIOpenGL::FOpenGLNativeWindowDesc>{};
    }

    /**
     * INFO: Validate the native window handles and convert the window system.
     */

    const Lumen::FNativeWindowHandles &Handles = *InDesc.NativeWindow;
    const Lumen::TOptional WindowSystem        = ToOpenGLWindowSystem( Handles.WindowSystem );
    if ( not WindowSystem or Handles.NativeWindow == 0U )
    {
        return Lumen::RendererFailure( Lumen::ERendererError::InvalidDesc,
                                       "Native window handles are incomplete or the window system is unsupported." );
    }

    /**
     * INFO: Build the OpenGL native window descriptor from the validated handles.
     */

    return Lumen::TOptional<Lumen::RHIOpenGL::FOpenGLNativeWindowDesc>{ Lumen::RHIOpenGL::FOpenGLNativeWindowDesc{
        .WindowSystem           = *WindowSystem,
        .NativeWindow           = Handles.NativeWindow,
        .NativeDisplay          = Handles.NativeDisplay,
        .NativeWindowAttachment = Handles.NativeWindowAttachment,
        .Extent                 = InExtent,
    } };
}

/* */

Lumen::TExpected<Lumen::TSharedRef<Lumen::RHI::IRHIModule>, Lumen::FRendererError>
CreateOpenGLModule ( const Lumen::TOptional<Lumen::RHIOpenGL::FOpenGLNativeWindowDesc> &InNativeWindow ) noexcept
{

    /**
     * INFO: Create the OpenGL module bound to the native window, or headless when there is none.
     */

    LUMEN_EXPECT( Module, InNativeWindow ? Lumen::RHIOpenGL::CreateRHIOpenGLModule( *InNativeWindow )
                                         : Lumen::RHIOpenGL::CreateRHIOpenGLModule() );
    return Module;
}

/* */

Lumen::TExpected<Lumen::RHI::FRHIAdapterInfo, Lumen::FRendererError>
SelectAdapter ( const Lumen::RHI::IRHIModule &InModule ) noexcept
{

    /**
     * INFO: Enumerate the adapters exposed by the module.
     */

    LUMEN_EXPECT( Adapters, InModule.EnumerateAdapters() );
    if ( Adapters.empty() ) [[unlikely]]
    {
        return Lumen::RendererFailure( Lumen::ERendererError::RHICreationFailed, "Adapter enumeration returned no adapters." );
    }

    /**
     * INFO: Prefer the first non-software adapter, falling back to the first adapter.
     */

    const Lumen::RHI::FRHIAdapterInfo *Chosen = Lumen::Algo::FindIf( Adapters, [] ( const Lumen::RHI::FRHIAdapterInfo &InAdapter )
    {
        return InAdapter.Type != Lumen::RHI::ERHIAdapterType::Software;
    } );
    if ( Chosen == nullptr )
    {
        Chosen = &Adapters.front();
    }

    return *Chosen;
}

/* */

Lumen::TExpected<Lumen::TSharedRef<Lumen::RHI::IRHIDevice>, Lumen::FRendererError> CreateDevice (
    Lumen::RHI::IRHIModule &InModule, const Lumen::RHI::FRHIAdapterInfo &InAdapter, const Lumen::Bool bPresentation ) noexcept
{

    using ERHICapabFlags = Lumen::RHI::ERHICapabilityFlags;

    /**
     * INFO: Build the device descriptor with the adapter and the required capability features.
     */

    Lumen::RHI::FRHIDeviceDesc DeviceDesc;
    DeviceDesc.AdapterId.Emplace( InAdapter.AdapterId );
    DeviceDesc.RequiredCapabilities.Features = ERHICapabFlags::DynamicRendering | ERHICapabFlags::TimelineSemaphores;

    /**
     * INFO: Require presentation support when presenting to a native window.
     */

    if ( bPresentation )
    {
        DeviceDesc.RequiredCapabilities.Features |= ERHICapabFlags::Presentation;
    }

    /**
     * INFO: Create the device on the selected adapter.
     */

    LUMEN_EXPECT( Device, InModule.CreateDevice( DeviceDesc ) );
    return Device;
}

/* */

Lumen::TExpected<Lumen::TSharedRef<Lumen::RHI::IRHISwapchain>, Lumen::FRendererError>
CreateSwapchain ( Lumen::RHI::IRHIDevice &InDevice,
                  const Lumen::RHIOpenGL::FOpenGLNativeWindowDesc &InNativeWindow,
                  const Lumen::RHI::FRHIExtent3D &InExtent ) noexcept
{
    /**
     * INFO: Create the OpenGL surface bridge for the native window.
     */

    LUMEN_EXPECT( Bridge, Lumen::RHIOpenGL::CreateRHIOpenGLSurfaceBridge( InNativeWindow ) );

    /**
     * INFO: Build the swapchain descriptor for the native window surface.
     */

    Lumen::RHI::FRHISwapchainDesc SwapchainDesc;
    SwapchainDesc.Surface = {
        .Type             = Lumen::RHI::ERHISurfaceType::Window,
        .NativeWindow     = InNativeWindow.NativeWindow,
        .NativeDisplay    = InNativeWindow.NativeDisplay,
        .bRequiresDisplay = InNativeWindow.NativeDisplay != 0U,
        .Bridge           = Bridge,
        .InitialExtent    = InExtent,
    };
    SwapchainDesc.Format     = Lumen::RHI::ERHIFormat::RGBA8Unorm;
    SwapchainDesc.Extent     = InExtent;
    SwapchainDesc.ImageCount = 3U;

    /**
     * INFO: Create the swapchain on the device.
     */

    LUMEN_EXPECT( Swapchain, InDevice.CreateSwapchain( SwapchainDesc ) );
    return Swapchain;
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
    FSelectedRenderBackend Selected;

    /**
     * INFO: Return the injected device directly when one is provided.
     */

    if ( InInjectedDevice )
    {
        Selected.Device.Emplace( *InInjectedDevice );
        Selected.AdapterName = ( *InInjectedDevice )->GetDebugName();
        return Selected;
    }

    /**
     * INFO: Reject requested backends other than OpenGL (or Auto).
     */

    if ( InDesc.Backend != ERendererBackend::Auto and InDesc.Backend != ERendererBackend::OpenGL )
    {
        return RendererFailure( ERendererError::CapabilityUnsupported, "Only the OpenGL backend (or Auto) is supported." );
    }

    /**
     * INFO: Convert the native window descriptor and create the OpenGL module.
     */

    LUMEN_EXPECT( NativeWindow, MakeNativeWindowDesc( InDesc, InExtent ) );
    LUMEN_EXPECT( Module, CreateOpenGLModule( NativeWindow ) );
    Selected.Module = Module;

    /**
     * INFO: Select the adapter and record its name, software type and memory.
     */

    LUMEN_EXPECT( Adapter, SelectAdapter( *Selected.Module ) );
    Selected.bSoftwareAdapter      = Adapter.Type == RHI::ERHIAdapterType::Software;
    Selected.AdapterName           = Adapter.Name;
    Selected.VideoMemoryTotalBytes = Adapter.DedicatedMemoryBytes.ValueOr( 0ULL );

    /**
     * INFO: Create the device on the selected module and adapter.
     */

    LUMEN_EXPECT( Device, CreateDevice( *Selected.Module, Adapter, NativeWindow.HasValue() ) );
    Selected.Device.Emplace( Device );

    /**
     * INFO: Create the swapchain when a native window is present.
     */

    if ( NativeWindow.HasValue() )
    {
        LUMEN_EXPECT( Swapchain, CreateSwapchain( **Selected.Device, *NativeWindow, InExtent ) );
        Selected.Swapchain = Swapchain;
    }

    return Selected;
}
