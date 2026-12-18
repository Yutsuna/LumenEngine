/**
 * @file DevConsoleModule.hpp
 * @brief The developer console provider: variables, commands and lines, without any view.
 */

#pragma once

#include <Core/CoreTypes.hpp>

#include <Console/Commands/ConsoleBusCommands.hpp>
#include <Console/Commands/ConsoleConfigCommands.hpp>
#include <Console/Commands/ConsoleIntrospectionCommands.hpp>
#include <Console/Commands/ConsoleSessionCommands.hpp>
#include <Console/ConsoleHistory.hpp>
#include <Console/ConsoleInterpreter.hpp>
#include <Console/ConsoleLogSink.hpp>
#include <Console/ConsoleRegistry.hpp>

#include <DevConsoleConfig.hpp>

#include <Engine/EngineConfig.hpp>
#include <Engine/EngineModule.hpp>
#include <Engine/EnginePlugin.hpp>

#include <Errors/RuntimeError.hpp>

#include <Filesystem/IFileSystem.hpp>

#include <Logging/LogSink.hpp>

#include <Parser/ParserValue.hpp>

#include <Services/ConsoleService.hpp>

#include <String/String.hpp>

#include <Templates/Vector.hpp>

namespace Lumen
{

namespace DevConsole
{

    /**
     * @class FDevConsoleModule
     * @brief Answers Console.RegisterVariable, RegisterCommand and Execute, and relays the log as Console.Output.
     * @details Starts after the engine providers and before the game's modules, so those can register what they expose. It
     *          draws nothing and reads no key: the view (FConsoleViewModule) is another module, which subscribes to
     *          Console.Output and calls Console.Execute. Executing a line publishes its echo, then its answers or its error,
     *          as Console.Output lines. Console.Complete answers what Tab offers, Console.History what the arrows walk, and
     *          Console.PromptChanged follows the input mode of a raw-line command (`lua`).
     */
    class FDevConsoleModule final : public Runtime::FEngineModule
    {
    public:

        /** @brief The console of a running engine, which reads and writes files through the default filesystem. */
        FDevConsoleModule ( Runtime::FEngineBus &InBus, const Runtime::FEngineConfig &InConfig ) noexcept;

        /** @param InFileSystem Where `exec` reads and the history lives; it must outlive the module. */
        FDevConsoleModule ( Runtime::FEngineBus &InBus,
                            const Runtime::FEngineConfig &InConfig,
                            Filesystem::IFileSystem &InFileSystem ) noexcept;

    protected:

        [[nodiscard]] Runtime::TRuntimeResult<void> OnStartImpl () noexcept override;
        void OnStopImpl () noexcept override;

    private:

        [[nodiscard]] Runtime::TRuntimeResult<void> OnRegisterVariable ( const Runtime::FBusRequestContext &InContext,
                                                                         const FConsoleVariableRegistration &InRequest ) noexcept;
        [[nodiscard]] Runtime::TRuntimeResult<void> OnRegisterCommand ( const Runtime::FBusRequestContext &InContext,
                                                                        const FConsoleCommandRegistration &InRequest ) noexcept;
        [[nodiscard]] Runtime::TRuntimeResult<void> OnRegisterScriptCommand ( const Runtime::FBusRequestContext &InContext,
                                                                              const FConsoleScriptCommand &InRequest ) noexcept;
        [[nodiscard]] Script::TScriptResult<FString> OnExecute ( const Runtime::FBusRequestContext &InContext,
                                                                 const FString &InLine ) noexcept;
        [[nodiscard]] TVector<FString> OnComplete ( const Runtime::FBusRequestContext &InContext,
                                                    const FString &InLine ) noexcept;
        [[nodiscard]] TVector<FString> OnHistory ( const Runtime::FBusRequestContext &InContext,
                                                   const FConsoleHistoryQuery &InQuery ) noexcept;
        void OnUnregisterOwner ( const FServiceOwnerRelease &InOwner ) noexcept;
        void OnFrameInput ( const Runtime::FBusFrameTick &InTick ) noexcept;

        /** @brief Publishes InText as Console.Output lines, one per line of text. */
        void PublishLines ( EConsoleLineKind InKind, FStringView InText ) noexcept;
        void ClearOutput () noexcept;

        /** @brief Publishes the prompt when the input mode changed it. */
        void PublishPrompt () noexcept;

        Filesystem::IFileSystem &FileSystem;
        Runtime::TPluginSettings<FDevConsoleConfig> Settings;
        Parser::FParserValue ConfigDocument;
        FConsoleRegistry Registry;
        FConsoleInterpreter Interpreter;
        FConsoleHistory History;
        FConsoleLogSink LogSink;
        FLogSinkRegistration LogRegistration; /**< Declared after the sink it points to, so it is released first. */
        Bool bHistoryLoaded = false;
        FString Prompt; /**< What Console.PromptChanged last carried. */

        FConsoleIntrospectionCommands IntrospectionCommands;
        FConsoleConfigCommands ConfigCommands;
        FConsoleBusCommands BusCommands;
        FConsoleSessionCommands SessionCommands;
    };

} // namespace DevConsole

} // namespace Lumen
