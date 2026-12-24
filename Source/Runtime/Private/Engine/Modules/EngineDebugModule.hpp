/**
 * @file EngineDebugModule.hpp
 * @brief Debug provider: samples the engine counters and answers by section, by name or by event.
 */

#pragma once

#include <Debug/DebugSampler.hpp>

#include <Engine/EngineBus.hpp>
#include <Engine/EngineConfig.hpp>
#include <Engine/EngineModule.hpp>
#include <Engine/EngineRuntime.hpp>
#include <Errors/RuntimeError.hpp>

#include <Services/DebugService.hpp>
#include <Services/RendererService.hpp>

namespace Lumen
{

namespace Runtime
{

    /**
     * @class FEngineDebugModule
     * @brief Reads every counter once per period and keeps the last statistics made of them.
     */
    class FEngineDebugModule final : public FEngineModule
    {
    public:

        /**
         * @param InConfig Outlives the module. Its frame cap is read at each sample: it can change while running.
         * @param InOutCounters Those of the running loop; each sample starts a new worst tick.
         */
        FEngineDebugModule ( FEngineBus &InBus, const FEngineConfig &InConfig, FRuntimeLoopCounters &InOutCounters ) noexcept;

    protected:

        [[nodiscard]] TRuntimeResult<void> OnStartImpl () noexcept override;

    private:

        [[nodiscard]] FDebugStats OnGetStats ( const FBusRequestContext &InContext, const FDebugStatsQuery &InQuery ) noexcept;
        [[nodiscard]] Script::TScriptResult<Script::FValue> OnGetStat ( const FBusRequestContext &InContext,
                                                                        const FString &InName ) noexcept;
        [[nodiscard]] Script::FValue OnFindStats ( const FBusRequestContext &InContext,
                                                   const FDebugStatsFilter &InFilter ) noexcept;
        [[nodiscard]] Script::TScriptResult<FDebugDisplay> OnDisplayInfo ( const FBusRequestContext &InContext,
                                                                           const FDebugDisplay &InDisplay ) noexcept;

        void OnFrameUpdate ( const FBusFrameTick &InTick ) noexcept;
        void OnFrameCompleted ( const FRenderFrameStatus &InStatus ) noexcept;
        void OnTechniqueChanged ( const FRenderTechniqueState &InState ) noexcept;

        [[nodiscard]] Internal::FDebugSample TakeSample ( Float64 InSeconds ) noexcept;

    private:

        const FEngineConfig &Config;
        FRuntimeLoopCounters &Counters;
        TOptional<FRenderFrameStatus> RenderStatus; /**< Of the open session. */
        Float64 PresentSeconds         = 0.0;
        UInt64 WorstPresentNanoseconds = 0ULL; /**< Since the last sample. */
        TOptional<Internal::FDebugSample> LastSample;
        FDebugStats Stats;
    };

} // namespace Runtime

} // namespace Lumen
