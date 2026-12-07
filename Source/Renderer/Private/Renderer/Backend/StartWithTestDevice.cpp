/**
 * @file StartWithTestDevice.cpp
 * @brief Implements the internal test hook.
 */

#include <Renderer/Backend/StartWithTestDevice.hpp>
#include <Renderer/Execution/RendererSession.hpp>

/**
 * Public
 */

Lumen::TExpected<void, Lumen::ERendererError> Lumen::StartWithTestDevice ( FRenderer &InRenderer,
                                                                           TSharedRef<RHI::IRHIDevice> InDevice,
                                                                           const FRendererDesc &InDesc,
                                                                           TSharedPtr<RHI::IRHISwapchain> InSwapchain ) noexcept
{
    FRendererInternalAccess::SetInjectedDevice( InRenderer, InDevice, InSwapchain );
    return InRenderer.Start( InDesc );
}
