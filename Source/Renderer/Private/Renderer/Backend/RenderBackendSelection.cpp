/**
 * @file RenderBackendSelection.cpp
 * @brief Keeps composition-root backend setup behind the renderer boundary.
 */

#include <Renderer/Backend/RenderBackendSelection.hpp>

#include <Logging/Logger.hpp>
#include <Templates/Unexpected.hpp>

#include <RHI/Device/IRHIDevice.hpp>
#include <RHI/Module/RHIAdapterInfo.hpp>
#include <RHI/Types/RHICapabilities.hpp>

#include <RHIOpenGL/RHIOpenGLModule.hpp>
#include <RHIOpenGL/RHIOpenGLSurfaceBridge.hpp>

namespace
{

LUMEN_LOG_DEFINE_CATEGORY( LogRenderBackend, "RenderBackend" );

[[nodiscard]] Lumen::TOptional<Lumen::RHIOpenGL::EOpenGLNativeWindowSystem>
ToOpenGLWindowSystem ( const Lumen::ENativeWindowSystem InWindowSystem ) noexcept
{
    using EOpenGLNativeWindowSystem = Lumen::RHIOpenGL::EOpenGLNativeWindowSystem;

    switch ( InWindowSystem )
    {
    case Lumen::ENativeWindowSystem::Win32:
        return Lumen::TOptional<EOpenGLNativeWindowSystem>( EOpenGLNativeWindowSystem::Win32 );
    case Lumen::ENativeWindowSystem::X11:
        return Lumen::TOptional<EOpenGLNativeWindowSystem>( EOpenGLNativeWindowSystem::X11 );
    case Lumen::ENativeWindowSystem::Wayland:
        return Lumen::TOptional<EOpenGLNativeWindowSystem>( EOpenGLNativeWindowSystem::Wayland );
    case Lumen::ENativeWindowSystem::Unknown:
    default:
        return {};
    }
}

} // namespace

Lumen::TExpected<Lumen::FSelectedRenderBackend, Lumen::ERendererError>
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
        return MakeUnexpected( ERendererError::CapabilityUnsupported );
    }

    TOptional<RHIOpenGL::FOpenGLNativeWindowDesc> NativeWindow;
    if ( InDesc.NativeWindow.HasValue() )
    {
        const FNativeWindowHandles &Handles = *InDesc.NativeWindow;
        const auto WindowSystem             = ToOpenGLWindowSystem( Handles.WindowSystem );
        if ( not WindowSystem or Handles.NativeWindow == 0U )
        {
            return MakeUnexpected( ERendererError::InvalidDesc );
        }
        NativeWindow.Emplace( RHIOpenGL::FOpenGLNativeWindowDesc{
            .WindowSystem           = *WindowSystem,
            .NativeWindow           = Handles.NativeWindow,
            .NativeDisplay          = Handles.NativeDisplay,
            .NativeWindowAttachment = Handles.NativeWindowAttachment,
            .Extent                 = InExtent,
        } );
    }

    const auto ModuleResult =
        NativeWindow ? RHIOpenGL::CreateRHIOpenGLModule( *NativeWindow ) : RHIOpenGL::CreateRHIOpenGLModule();
    if ( not ModuleResult ) [[unlikely]]
    {
        LUMEN_LOG_ERROR( LogRenderBackend, "Backend module creation failed: {}", ModuleResult.Error().Message );
        return MakeUnexpected( ERendererError::RHICreationFailed );
    }
    Selected.Module = *ModuleResult;

    auto Adapters = Selected.Module->EnumerateAdapters();
    if ( not Adapters or Adapters->empty() ) [[unlikely]]
    {
        if ( not Adapters )
        {
            LUMEN_LOG_ERROR( LogRenderBackend, "Adapter enumeration failed: {}", Adapters.Error().Message );
        }
        return MakeUnexpected( ERendererError::RHICreationFailed );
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
    auto DeviceResult = Selected.Module->CreateDevice( DeviceDesc );
    if ( not DeviceResult ) [[unlikely]]
    {
        LUMEN_LOG_ERROR( LogRenderBackend, "Device creation failed: {}", DeviceResult.Error().Message );
        return MakeUnexpected( ERendererError::RHICreationFailed );
    }
    Selected.Device.Emplace( *DeviceResult );

    if ( InDesc.NativeWindow.HasValue() )
    {
        auto BridgeResult = RHIOpenGL::CreateRHIOpenGLSurfaceBridge( *NativeWindow );
        if ( not BridgeResult ) [[unlikely]]
        {
            LUMEN_LOG_ERROR( LogRenderBackend, "Surface creation failed: {}", BridgeResult.Error().Message );
            return MakeUnexpected( ERendererError::RHICreationFailed );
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
        SwapchainDesc.Format     = RHI::ERHIFormat::RGBA8Unorm;
        SwapchainDesc.Extent     = InExtent;
        SwapchainDesc.ImageCount = 3U;
        auto SwapchainResult     = ( *Selected.Device )->CreateSwapchain( SwapchainDesc );
        if ( not SwapchainResult ) [[unlikely]]
        {
            LUMEN_LOG_ERROR( LogRenderBackend, "Swapchain creation failed: {}", SwapchainResult.Error().Message );
            return MakeUnexpected( ERendererError::RHICreationFailed );
        }
        Selected.Swapchain = *SwapchainResult;
    }

    return Selected;
}
