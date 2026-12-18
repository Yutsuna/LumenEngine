/**
 * @file ConsoleIntrospectionCommands.hpp
 * @brief `help` and `list`: what can be typed in the console.
 */

#pragma once

#include <Core/CoreTypes.hpp>

#include <Console/ConsoleInterpreter.hpp>
#include <Console/ConsoleRegistrar.hpp>
#include <Console/ConsoleRegistry.hpp>

#include <Engine/EngineBus.hpp>
#include <Errors/RuntimeError.hpp>

#include <Script/ScriptError.hpp>

#include <String/String.hpp>

namespace Lumen
{

namespace DevConsole
{

    /**
     * @struct FHelpArguments
     * @brief Arguments of `help`.
     */
    struct FHelpArguments final
    {
        FString Name; /**< A command, variable or scriptable topic; empty lists the commands and variables. */
    };

    /**
     * @struct FListArguments
     * @brief Arguments of `list`.
     */
    struct FListArguments final
    {
        FString Prefix; /**< Only the names starting with it (any case). */
    };

    /**
     * @class FConsoleIntrospectionCommands
     * @brief Registers `help` and `list`, which describe the registry and the scriptable bus topics.
     */
    class FConsoleIntrospectionCommands final
    {
    public:

        FConsoleIntrospectionCommands ( Runtime::FEngineBus &InBus,
                                        FConsoleRegistry &InRegistry,
                                        const FConsoleInterpreter &InInterpreter ) noexcept;

        [[nodiscard]] Runtime::TRuntimeResult<void> Register ( Runtime::FConsoleRegistrar &InConsole ) noexcept;

    private:

        [[nodiscard]] Script::TScriptResult<FString> OnHelp ( const FHelpArguments &InArguments ) noexcept;
        [[nodiscard]] Script::TScriptResult<FString> OnList ( const FListArguments &InArguments ) noexcept;

        [[nodiscard]] FString Overview () noexcept;

        Runtime::FEngineBus &Bus;
        FConsoleRegistry &Registry;
        const FConsoleInterpreter &Interpreter;
    };

} // namespace DevConsole

} // namespace Lumen
