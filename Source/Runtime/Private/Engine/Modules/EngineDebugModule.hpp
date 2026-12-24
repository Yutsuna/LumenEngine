/**
 * @file EngineDebugModule.hpp
 * @brief Debug provider: samples the engine counters and answers by section, by name or by event; records captures.
 */

#pragma once

#include <Debug/DebugCapture.hpp>
#include <Debug/DebugCustomStats.hpp>
#include <Debug/DebugSampler.hpp>

#include <Engine/EngineBus.hpp>
#include <Engine/EngineConfig.hpp>
#include <Engine/EngineModule.hpp>
#include <Engine/EngineRuntime.hpp>
#include <Errors/RuntimeError.hpp>

#include <Services/DebugService.hpp>
#include <Services/RendererService.hpp>
#include <Services/ServiceOwner.hpp>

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
         * @param InOutCounters Those of the running loop. The module takes its worst tick away at each frame.
         */
        FEngineDebugModule ( FEngineBus &InBus, const FEngineConfig &InConfig, FRuntimeLoopCounters &InOutCounters ) noexcept;

    protected:

        [[nodiscard]] TRuntimeResult<void> OnStartImpl () noexcept override;
        void OnStopImpl () noexcept override;

    private:

        /**
         * @struct FRunningCapture
         * @brief A capture, and its own pace.
         */
        struct FRunningCapture final
        {
            Internal::FDebugCapture Capture;
            Internal::FDebugReader Reader;
            Float64 StartSeconds = 0.0; /**< When the first period began. */
        };

        [[nodiscard]] FDebugStats OnGetStats ( const FBusRequestContext &InContext, const FDebugStatsQuery &InQuery ) noexcept;
        [[nodiscard]] Script::TScriptResult<Script::FValue> OnGetStat ( const FBusRequestContext &InContext,
                                                                        const FString &InName ) noexcept;
        [[nodiscard]] Script::FValue OnFindStats ( const FBusRequestContext &InContext,
                                                   const FDebugStatsFilter &InFilter ) noexcept;
        [[nodiscard]] Script::TScriptResult<FDebugDisplay> OnDisplayInfo ( const FBusRequestContext &InContext,
                                                                           const FDebugDisplay &InDisplay ) noexcept;
        [[nodiscard]] TRuntimeResult<void> OnSetStat ( const FBusRequestContext &InContext,
                                                       const FDebugCustomStat &InStat ) noexcept;
        [[nodiscard]] Script::TScriptResult<FString> OnStartCapture ( const FBusRequestContext &InContext,
                                                                      const FDebugCaptureRequest &InRequest ) noexcept;
        [[nodiscard]] Script::TScriptResult<FDebugCaptureResult> OnStopCapture ( const FBusRequestContext &InContext,
                                                                                 const FDebugCaptureStop &InStop ) noexcept;

        void OnUnregisterOwner ( const FServiceOwnerRelease &InRelease ) noexcept;
        void OnFrameUpdate ( const FBusFrameTick &InTick ) noexcept;
        void OnFrameCompleted ( const FRenderFrameStatus &InStatus ) noexcept;
        void OnTechniqueChanged ( const FRenderTechniqueState &InState ) noexcept;

        /** @brief FDebugReader::KeepWorst for every reader. */
        void KeepWorst ( Float64 InTickSeconds, UInt64 InPresentNanoseconds ) noexcept;
        void SampleService ( Float64 InSeconds ) noexcept;
        void SampleCapture ( Float64 InSeconds ) noexcept;
        /** @brief Ends the running capture and announces it. */
        FDebugCaptureResult FinishCapture () noexcept;

        /** @brief The last statistics of the service, with the custom ones as they are now. */
        [[nodiscard]] FDebugStats ReadStats () noexcept;
        /** @brief New statistics for a reader, since its last sample. */
        [[nodiscard]] FDebugStats TakeStats ( Internal::FDebugReader &InOutReader, Float64 InSeconds ) noexcept;
        [[nodiscard]] Internal::FDebugSample TakeSample ( const Internal::FDebugReader &InReader, Float64 InSeconds ) noexcept;

    private:

        const FEngineConfig &Config;
        FRuntimeLoopCounters &Counters;
        TOptional<FRenderFrameStatus> RenderStatus; /**< Of the open session. */
        Float64 PresentSeconds = 0.0;
        Internal::FDebugCustomStats CustomStats;
        Internal::FDebugReader Service;
        FDebugStats Stats; /**< The last ones of Service. */
        TOptional<FRunningCapture> Running;
    };

} // namespace Runtime

} // namespace Lumen
