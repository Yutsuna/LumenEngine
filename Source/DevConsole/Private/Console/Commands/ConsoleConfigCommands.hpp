/**
 * @file ConsoleConfigCommands.hpp
 * @brief `get` and `set`: variables and the startup configuration.
 */

#pragma once

#include <Core/CoreTypes.hpp>

#include <Console/ConsoleInterpreter.hpp>
#include <Console/ConsoleRegistrar.hpp>
#include <Console/ConsoleRegistry.hpp>

#include <Errors/RuntimeError.hpp>

#include <Parser/ParserValue.hpp>

#include <Script/ScriptError.hpp>

#include <String/String.hpp>

namespace Lumen
{

namespace DevConsole
{

    /** @brief Arguments of `get`. */
    struct FGetArguments final
    {
        FString Path; /**< A variable, or a dotted path in the startup configuration (RenderingConfig.MaxFrameRate). */
    };

    /** @brief Arguments of `set`. */
    struct FSetArguments final
    {
        FString Path;
        FString Value; /**< Read as a literal: 30, true, "text", {...}, or a bare word. */
    };

    /**
     * @class FConsoleConfigCommands
     * @brief Registers `get` and `set`.
     * @details Every variable can be read and written. The configuration the engine started with can only
     *          be read: changing a value there needs a restart, which `set` says by naming the path.
     */
    class FConsoleConfigCommands final
    {
    public:

        /** @param InConfig The startup configuration as a document; it must outlive the commands. */
        FConsoleConfigCommands ( FConsoleRegistry &InRegistry,
                                 FConsoleInterpreter &InInterpreter,
                                 const Parser::FParserValue &InConfig ) noexcept;

        [[nodiscard]] Runtime::TRuntimeResult<void> Register ( Runtime::FConsoleRegistrar &InConsole ) noexcept;

    private:

        [[nodiscard]] Script::TScriptResult<FString> OnGet ( const FGetArguments &InArguments ) noexcept;
        [[nodiscard]] Script::TScriptResult<FString> OnSet ( const FSetArguments &InArguments ) noexcept;

        FConsoleRegistry &Registry;
        FConsoleInterpreter &Interpreter;
        const Parser::FParserValue &Config;
    };

} // namespace DevConsole

} // namespace Lumen
