/**
 * @file DevConsoleModule.hpp
 * @brief The headless Lua console provider.
 */

#pragma once

#include <Core/CoreTypes.hpp>

#include <Console/ConsoleHistory.hpp>
#include <Console/ConsoleLogSink.hpp>

#include <DevConsoleConfig.hpp>

#include <Engine/EngineConfig.hpp>
#include <Engine/EngineModule.hpp>
#include <Engine/EnginePlugin.hpp>

#include <Errors/RuntimeError.hpp>

#include <Filesystem/IFileSystem.hpp>

#include <Logging/LogSink.hpp>

#include <Scripting/ModService.hpp>
#include <Scripting/ReplService.hpp>

#include <Services/ConsoleService.hpp>

#include <String/String.hpp>

#include <Templates/Vector.hpp>

namespace Lumen
{

namespace DevConsole
{

    /**
     * @class FDevConsoleModule
     * @brief Evaluates console input through Scripting and publishes output, history and completion.
     * @details The module owns no parser and no command registry. The view only knows the topics in ConsoleService.hpp.
     */
    class FDevConsoleModule final : public Runtime::FEngineModule
    {
    public:

        /** @brief The console of a running engine, which keeps its history on the default filesystem. */
        FDevConsoleModule ( Runtime::FEngineBus &InBus, const Runtime::FEngineConfig &InConfig ) noexcept;

        /** @param InFileSystem Where the history lives; it must outlive the module. */
        FDevConsoleModule ( Runtime::FEngineBus &InBus,
                            const Runtime::FEngineConfig &InConfig,
                            Filesystem::IFileSystem &InFileSystem ) noexcept;

    protected:

        [[nodiscard]] Runtime::TRuntimeResult<void> OnStartImpl () noexcept override;
        void OnStopImpl () noexcept override;

    private:

        [[nodiscard]] Script::TScriptResult<FString> OnExecute ( const Runtime::FBusRequestContext &InContext,
                                                                 const FString &InLine ) noexcept;
        [[nodiscard]] TVector<FString> OnComplete ( const Runtime::FBusRequestContext &InContext,
                                                    const FString &InLine ) noexcept;
        [[nodiscard]] TVector<FString> OnHistory ( const Runtime::FBusRequestContext &InContext,
                                                   const FConsoleHistoryQuery &InQuery ) noexcept;
        [[nodiscard]] Script::TScriptResult<EConsoleTheme> OnSetTheme ( const Runtime::FBusRequestContext &InContext,
                                                                        const FConsoleThemeRequest &InRequest ) noexcept;
        void OnAttachedModChanged ( const Scripting::FAttachedMod &InMod ) noexcept;
        void OnFrameInput ( const Runtime::FBusFrameTick &InTick ) noexcept;

        /** @brief Publishes InText as Console.Output lines, one per line of text. */
        void PublishLines ( EConsoleLineKind InKind, FStringView InText ) noexcept;

        /** @brief Publishes the REPL prompt when it changed. */
        void PublishPrompt () noexcept;

        Filesystem::IFileSystem &FileSystem;
        Runtime::TPluginSettings<FDevConsoleConfig> Settings;
        FConsoleHistory History;
        FConsoleLogSink LogSink;
        FLogSinkRegistration LogRegistration;
        Bool bHistoryLoaded = false;
        FString Prompt;
        EConsoleTheme Theme = EConsoleTheme::Mocha;
    };

} // namespace DevConsole

} // namespace Lumen
