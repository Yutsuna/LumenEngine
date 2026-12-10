/**
 * @file StartWithTestDevice.hpp
 * @brief Internal test hook: starts a renderer with an injected RHI device.
 */

#pragma once

#include <Renderer/Execution/Renderer.hpp>

#include <Memory/SharedPtr.hpp>
#include <RHI/Device/IRHIDevice.hpp>
#include <RHI/Presentation/IRHISwapchain.hpp>
#include <Templates/Expected.hpp>
#include <Templates/Optional.hpp>

namespace Lumen
{

/** @brief Starts InRenderer using InDevice instead of a production backend device. */
[[nodiscard]] TExpected<void, FRendererError>
StartWithTestDevice ( FRenderer &InRenderer,
                      TSharedRef<RHI::IRHIDevice> InDevice,
                      const FRendererDesc &InDesc,
                      TSharedPtr<RHI::IRHISwapchain> InSwapchain = nullptr ) noexcept;

} // namespace Lumen
