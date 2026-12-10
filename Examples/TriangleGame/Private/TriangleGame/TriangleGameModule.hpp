/**
 * @file TriangleGameModule.hpp
 * @brief Composes the triangle world, input actions and render services.
 */

#pragma once

#include <Game/Game.hpp>
#include <TriangleGame/TriangleActor.hpp>

namespace Lumen
{

namespace TriangleGame
{

    /**
     * @class FTriangleGameModule
     * @brief Owns the scene leases and translates actions into actor commands.
     */
    class FTriangleGameModule final : public Runtime::FEngineModule
    {
    public:

        using FEngineModule::FEngineModule;

    protected:

        [[nodiscard]] Runtime::TRuntimeResult<void> OnStartImpl () noexcept override;

    private:

        void OnSpinInput ( const FInputAxis2D &InAxis ) noexcept;
        void OnResetInput () noexcept;

    private:

        FWorldOwner World;
        FOrbitHandle Orbit;
        FRenderSession Session;
        TActorRef<ATriangleActor> Triangle;
    };

} // namespace TriangleGame

} // namespace Lumen
