/**
 * @file RenderSession.hpp
 * @brief Owns the Lumina path-tracing render session.
 */

#pragma once

#include <Launch/LaunchError.hpp>
#include <Services/RenderService.hpp>
#include <Services/WorldService.hpp>

namespace Lumen
{

/**
 * @class FLuminaRenderSession
 * @brief Opens and owns the renderer session created from the Lumina world.
 */
class FLuminaRenderSession final
{
public:

    explicit FLuminaRenderSession ( Launch::FWorldHandle &InWorld ) noexcept;

    /**
     * @brief Opens a render session using the Lumina path tracer feature.
     * @param InRenderer Render service providing sessions.
     */
    [[nodiscard]] Launch::TLaunchResult<void> Open ( Launch::IRenderService &InRenderer ) noexcept;

private:

    Launch::FWorldHandle *World = nullptr;
    Launch::FRenderSession Session;
};

} // namespace Lumen
