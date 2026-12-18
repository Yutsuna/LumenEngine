/**
 * @file ScriptConsoleCommands.hpp
 * @brief `script.languages` and `script.api`: what scripts can use.
 */

#pragma once

#include <Core/CoreTypes.hpp>

#include <Console/ConsoleRegistrar.hpp>

#include <Engine/EngineBus.hpp>

#include <Errors/RuntimeError.hpp>

#include <ScriptLanguageCatalog.hpp>

#include <Script/ScriptError.hpp>

#include <String/String.hpp>

namespace Lumen
{

namespace Scripting
{

    /**
     * @struct FScriptApiArguments
     * @brief Arguments of `script.api`.
     */
    struct FScriptApiArguments final
    {
        FString Name; /**< A namespace, or one qualified function; empty lists the namespaces. */
    };

    /**
     * @class FScriptConsoleCommands
     * @brief Registers the console commands that describe the script API and the registered languages.
     * @details The API shown is the full one: a context sees the subset its permissions allow.
     */
    class FScriptConsoleCommands final
    {
    public:

        FScriptConsoleCommands ( Runtime::FEngineBus &InBus, FScriptLanguageCatalog &InCatalog ) noexcept;

        [[nodiscard]] Runtime::TRuntimeResult<void> Register ( Runtime::FConsoleRegistrar &InConsole ) noexcept;

    private:

        [[nodiscard]] Script::TScriptResult<FString> OnLanguages ( const Runtime::FConsoleNoArguments &InArguments ) noexcept;
        [[nodiscard]] Script::TScriptResult<FString> OnApi ( const FScriptApiArguments &InArguments ) noexcept;

        Runtime::FEngineBus &Bus;
        FScriptLanguageCatalog &Catalog;
    };

} // namespace Scripting

} // namespace Lumen
