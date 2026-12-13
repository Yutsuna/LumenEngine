/**
 * @file PathTracingGameModule.hpp
 * @brief Composes the path traced showcase: world, environment, props and render session.
 */

#pragma once

#include <Game/Game.hpp>

namespace Lumen
{

namespace PathTracingGame
{

    /**
     * @class FPathTracingGameModule
     * @brief Owns the scene leases and translates actions into engine requests. No actor of its own:
     *        everything it drives (sky, sun, clouds, accumulation) belongs to the engine.
     */
    class FPathTracingGameModule final : public Runtime::FEngineModule
    {
    public:

        using FEngineModule::FEngineModule;

    protected:

        [[nodiscard]] Runtime::TRuntimeResult<void> OnStartImpl () noexcept override;

    private:

        void OnAtmosphereInput ( const FInputAxis2D &InAxis ) noexcept;
        void OnResetInput () noexcept;

    private:

        FWorldOwner World;
        FOrbitHandle Orbit;
        FEnvironmentHandle Environment;
        FRenderSession Session;
    };

} // namespace PathTracingGame

} // namespace Lumen
