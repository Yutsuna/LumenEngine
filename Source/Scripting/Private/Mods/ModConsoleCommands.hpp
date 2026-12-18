/**
 * @file ModConsoleCommands.hpp
 * @brief The `mod.*` console commands: creating, loading, reloading and inspecting mods from the game.
 */

#pragma once

#include <Core/CoreTypes.hpp>

#include <Console/ConsoleRegistrar.hpp>

#include <Errors/RuntimeError.hpp>

#include <Mods/ModManager.hpp>

#include <Script/ScriptError.hpp>

#include <String/String.hpp>

namespace Lumen
{

namespace Scripting
{

    /**
     * @struct FModNameArguments
     * @brief Arguments of the commands that act on one mod.
     */
    struct FModNameArguments final
    {
        FString Name;
    };

    /**
     * @struct FModNewArguments
     * @brief Arguments of `mod.new`.
     */
    struct FModNewArguments final
    {
        FString Name;
        FString Language; /**< Empty: the language of the template. */
    };

    /**
     * @struct FModGrantArguments
     * @brief Arguments of `mod.grant`.
     */
    struct FModGrantArguments final
    {
        FString Name;
        FString Pattern; /**< `World.*`, `Renderer.Create*`: patterns over qualified API names. */
    };

    /**
     * @class FModConsoleCommands
     * @brief Registers the `mod.*` commands over a FModManager; each prints the sentence the manager answers.
     */
    class FModConsoleCommands final
    {
    public:

        explicit FModConsoleCommands ( FModManager &InMods ) noexcept;

        [[nodiscard]] Runtime::TRuntimeResult<void> Register ( Runtime::FConsoleRegistrar &InConsole ) noexcept;

    private:

        [[nodiscard]] Script::TScriptResult<FString> OnList ( const Runtime::FConsoleNoArguments &InArguments ) noexcept;
        [[nodiscard]] Script::TScriptResult<FString> OnNew ( const FModNewArguments &InArguments ) noexcept;
        [[nodiscard]] Script::TScriptResult<FString> OnLoad ( const FModNameArguments &InArguments ) noexcept;
        [[nodiscard]] Script::TScriptResult<FString> OnUnload ( const FModNameArguments &InArguments ) noexcept;
        [[nodiscard]] Script::TScriptResult<FString> OnReload ( const FModNameArguments &InArguments ) noexcept;
        [[nodiscard]] Script::TScriptResult<FString> OnOpen ( const FModNameArguments &InArguments ) noexcept;
        [[nodiscard]] Script::TScriptResult<FString> OnAttach ( const FModNameArguments &InArguments ) noexcept;
        [[nodiscard]] Script::TScriptResult<FString> OnDetach ( const Runtime::FConsoleNoArguments &InArguments ) noexcept;
        [[nodiscard]] Script::TScriptResult<FString> OnGrant ( const FModGrantArguments &InArguments ) noexcept;

        FModManager &Mods;
    };

} // namespace Scripting

} // namespace Lumen
