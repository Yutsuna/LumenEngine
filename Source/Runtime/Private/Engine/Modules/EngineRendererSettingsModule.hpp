/**
 * @file EngineRendererSettingsModule.hpp
 * @brief Console surface of the renderer: the live technique and the path tracing budget.
 */

#pragma once

#include <Engine/EngineBus.hpp>
#include <Engine/EngineModule.hpp>
#include <Errors/RuntimeError.hpp>

#include <Script/ScriptError.hpp>

#include <Services/RendererService.hpp>

namespace Lumen
{

namespace Runtime
{

    /**
     * @class FEngineRendererSettingsModule
     * @brief Exposes `Renderer.Technique` and `Renderer.PathTracing.*` as console variables.
     * @details A client of the renderer provider like any other: it learns the session from the retained
     *          `Renderer.TechniqueChanged` and acts through `Renderer.SetTechnique`, so it owns no
     *          renderer state and works for whichever session is open. With no session a read returns the
     *          defaults and a write fails with `Unavailable`. A write is a request: the effective
     *          technique, which is what reads return, follows on the render thread a frame later.
     *          Like the Runtime settings it must start after the console provider, which is why
     *          `FEngineRuntime` composes it right after the plugins.
     */
    class FEngineRendererSettingsModule final : public FEngineModule
    {
    public:

        explicit FEngineRendererSettingsModule ( FEngineBus &InBus ) noexcept;

    protected:

        [[nodiscard]] TRuntimeResult<void> OnStartImpl () noexcept override;

    private:

        void OnTechniqueChanged ( const FRenderTechniqueState &InState ) noexcept;

        [[nodiscard]] ERenderTechnique GetTechnique () const noexcept;
        [[nodiscard]] Script::TScriptResult<void> SetTechnique ( const ERenderTechnique &InValue ) noexcept;

        [[nodiscard]] UInt32 GetMaxBounces () const noexcept;
        [[nodiscard]] Script::TScriptResult<void> SetMaxBounces ( const UInt32 &InValue ) noexcept;
        [[nodiscard]] UInt32 GetTargetSamples () const noexcept;
        [[nodiscard]] Script::TScriptResult<void> SetTargetSamples ( const UInt32 &InValue ) noexcept;
        [[nodiscard]] Bool GetDenoise () const noexcept;
        [[nodiscard]] Script::TScriptResult<void> SetDenoise ( const Bool &InValue ) noexcept;
        [[nodiscard]] Bool GetAutoExposure () const noexcept;
        [[nodiscard]] Script::TScriptResult<void> SetAutoExposure ( const Bool &InValue ) noexcept;
        [[nodiscard]] Float32 GetExposure () const noexcept;
        [[nodiscard]] Script::TScriptResult<void> SetExposure ( const Float32 &InValue ) noexcept;

        /**
         * @brief Validates an edited budget, keeps it, and sends it when path tracing is the running technique.
         * @details While raster runs the budget is only kept: editing it must not switch the technique.
         */
        [[nodiscard]] Script::TScriptResult<void> ApplyPathTracing ( const FPathTracingDesc &InEdited ) noexcept;

    private:

        FRenderTechniqueState State;
    };

} // namespace Runtime

} // namespace Lumen
