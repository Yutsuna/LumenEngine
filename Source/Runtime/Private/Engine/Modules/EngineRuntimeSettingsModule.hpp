/**
 * @file EngineRuntimeSettingsModule.hpp
 * @brief Console surface of the Runtime itself: live loop settings, quit and frame statistics.
 */

#pragma once

#include <Engine/EngineBus.hpp>
#include <Engine/EngineModule.hpp>
#include <Errors/RuntimeError.hpp>

#include <Console/ConsoleRegistrar.hpp>

#include <Renderer/Execution/RenderFrameTypes.hpp>

#include <Script/ScriptError.hpp>

#include <String/String.hpp>

namespace Lumen
{

namespace Runtime
{

    /**
     * @struct FRuntimeStat
     * @brief What the `stat` command prints.
     */
    struct FRuntimeStat final
    {
        UInt64 FrameCount                = 0ULL;
        Float64 FrameMilliseconds        = 0.0; /**< Duration of the last frame, pacing wait included. */
        Float64 AverageFrameMilliseconds = 0.0; /**< Exponential average over the recent frames. */
        Bool bHasRenderer                = false;
        FRenderFrameStatus Renderer{}; /**< Latest Renderer.FrameCompleted, once one arrived. */
    };

    /**
     * @class FEngineRuntimeSettingsModule
     * @brief Exposes what the loop reads every frame as console variables, plus `quit` and `stat`.
     * @details The variables are the configuration fields themselves, under their configuration
     *          paths (`RenderingConfig.MaxFrameRate`, `RuntimeConfig.MaxFrameTime`): one name for
     *          the command line and the console, and the configuration stays what is running.
     *          Everything happens on the game thread, where the loop reads them. It must start after
     *          the console provider (a plugin), which is why `FEngineRuntime` composes it right after
     *          the plugins: registering earlier would find nobody to answer.
     */
    class FEngineRuntimeSettingsModule final : public FEngineModule
    {
    public:

        FEngineRuntimeSettingsModule ( FEngineBus &InBus, UInt32 &InOutMaxFrameRate, Float64 &InOutMaxFrameTime ) noexcept;

    protected:

        [[nodiscard]] TRuntimeResult<void> OnStartImpl () noexcept override;

    private:

        [[nodiscard]] UInt32 GetMaxFrameRate () const noexcept;
        [[nodiscard]] Script::TScriptResult<void> SetMaxFrameRate ( const UInt32 &InValue ) noexcept;
        [[nodiscard]] Float64 GetMaxFrameTime () const noexcept;
        [[nodiscard]] Script::TScriptResult<void> SetMaxFrameTime ( const Float64 &InValue ) noexcept;

        [[nodiscard]] Script::TScriptResult<FString> OnQuit ( const FConsoleNoArguments &InArguments ) noexcept;
        [[nodiscard]] Script::TScriptResult<FString> OnStat ( const FConsoleNoArguments &InArguments ) noexcept;

        void OnFrameUpdate ( const FBusFrameTick &InTick ) noexcept;
        void OnFrameCompleted ( const FRenderFrameStatus &InStatus ) noexcept;

    private:

        UInt32 &MaxFrameRate;
        Float64 &MaxFrameTime;
        FRuntimeStat Stat;
    };

} // namespace Runtime

} // namespace Lumen
