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
     * @brief Owns the scene leases and translates actions into engine requests.
     */
    class FPathTracingGameModule final : public Runtime::FEngineModule
    {
    public:

        using FEngineModule::FEngineModule;

    protected:

        [[nodiscard]] Runtime::TRuntimeResult<void> OnStartImpl () noexcept override;

    private:

        void OnAtmosphereInput ( const FInputAxis2D &InAxis ) noexcept;
        void OnResetInputs () noexcept;

    private:

        FWorldOwner World;
        FOrbitHandle Orbit;
        FRenderSession Session;
    };

} // namespace PathTracingGame

} // namespace Lumen
