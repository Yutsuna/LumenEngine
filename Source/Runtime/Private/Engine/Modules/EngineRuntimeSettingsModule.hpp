/**
 * @file EngineRuntimeSettingsModule.hpp
 * @brief Live runtime loop settings and statistics service.
 */

#pragma once

#include <Engine/EngineBus.hpp>
#include <Engine/EngineModule.hpp>
#include <Errors/RuntimeError.hpp>

#include <Services/RendererService.hpp>
#include <Services/RuntimeService.hpp>

namespace Lumen
{

namespace Runtime
{

    /**
     * @class FEngineRuntimeSettingsModule
     * @brief Owns frame statistics and applies validated settings to the loop's configuration fields.
     */
    class FEngineRuntimeSettingsModule final : public FEngineModule
    {
    public:

        FEngineRuntimeSettingsModule ( FEngineBus &InBus, UInt32 &InOutMaxFrameRate, Float64 &InOutMaxFrameTime ) noexcept;

    protected:

        [[nodiscard]] TRuntimeResult<void> OnStartImpl () noexcept override;

    private:

        [[nodiscard]] FRuntimeLoopSettings OnGetLoopSettings ( const FBusRequestContext &InContext,
                                                               const FRuntimeServiceQuery &InQuery ) noexcept;
        [[nodiscard]] FRuntimeLoopSettingsResult OnSetLoopSettings ( const FBusRequestContext &InContext,
                                                                     const FRuntimeLoopSettings &InSettings ) noexcept;
        [[nodiscard]] FRuntimeStat OnGetStatistics ( const FBusRequestContext &InContext,
                                                     const FRuntimeServiceQuery &InQuery ) noexcept;

        void OnFrameUpdate ( const FBusFrameTick &InTick ) noexcept;
        void OnFrameCompleted ( const FRenderFrameStatus &InStatus ) noexcept;

    private:

        UInt32 &MaxFrameRate;
        Float64 &MaxFrameTime;
        FRuntimeStat Stat;
    };

} // namespace Runtime

} // namespace Lumen
