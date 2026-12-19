/**
 * @file ConsoleService.hpp
 * @brief Developer console contract: Lua execution, completion, history and presentation.
 */

#pragma once

#include <Core/CoreTypes.hpp>

#include <Engine/EngineBus.hpp>

#include <Script/ScriptError.hpp>

#include <String/String.hpp>

#include <Templates/Vector.hpp>

namespace Lumen
{

/**
 * @enum EConsoleLineKind
 * @brief What one line of console output is.
 */
enum class EConsoleLineKind : UInt8
{
    Input,  /**< Echo of an executed line. */
    Result, /**< What a script returned or printed. */
    Error,
    Log,
};

/**
 * @enum EConsoleTheme
 * @brief The Catppuccin flavor the console view draws with.
 */
enum class EConsoleTheme : UInt8
{
    Latte,
    Frappe,
    Macchiato,
    Mocha,
};

/**
 * @struct FConsoleOutputLine
 * @brief One line appended to the console.
 */
struct FConsoleOutputLine final
{
    EConsoleLineKind Kind = EConsoleLineKind::Log;
    FString Text;
};

/**
 * @struct FConsoleHistoryQuery
 * @brief Payload of Console.History.
 */
struct FConsoleHistoryQuery final
{
    /* */
};

/**
 * @struct FConsoleClear
 * @brief Asks the console view to drop what it has displayed so far.
 */
struct FConsoleClear final
{
    /* */
};

/**
 * @struct FConsoleToggle
 * @brief Asks the console view to open or close.
 */
struct FConsoleToggle final
{
    /* */
};

/**
 * @struct FConsolePrompt
 * @brief What the input line shows before the text.
 */
struct FConsolePrompt final
{
    FString Text = "lua>";
};

/**
 * @struct FConsoleThemeRequest
 * @brief Payload of Console.SetTheme: the Catppuccin flavor to draw with from now on.
 */
struct FConsoleThemeRequest final
{
    EConsoleTheme Theme = EConsoleTheme::Mocha;
};

/**
 * @struct FConsoleThemeChanged
 * @brief Retained: the Catppuccin flavor the console view draws with.
 */
struct FConsoleThemeChanged final
{
    EConsoleTheme Theme = EConsoleTheme::Mocha;
};

/**
 * @struct FConsoleVisibility
 * @brief Whether the console view is open.
 */
struct FConsoleVisibility final
{
    Bool bVisible = false;
};

namespace Topics
{

    /**
     * @namespace Console
     * @brief Console topics.
     */
    namespace Console
    {

        /** @brief Evaluates one Lua chunk and returns its printed answer. */
        inline constexpr Runtime::TBusRequestTopic<FString, Script::TScriptResult<FString>> Execute = {
            .Name = "Console.Execute",
        };

        /** @brief Completions of a Lua line, as a view offers them on Tab. */
        inline constexpr Runtime::TBusRequestTopic<FString, TVector<FString>> Complete = {
            .Name = "Console.Complete",
        };

        /** @brief The lines executed so far, oldest first, as a view walks them with the arrows. */
        inline constexpr Runtime::TBusRequestTopic<FConsoleHistoryQuery, TVector<FString>> History = {
            .Name = "Console.History",
        };

        /** @brief Retained: the prompt of the input line. */
        inline constexpr Runtime::TBusEventTopic<FConsolePrompt> PromptChanged = {
            .Name      = "Console.PromptChanged",
            .Retention = Runtime::EBusTopicRetention::Latest,
        };

        /** @brief Every line the console appends, in order. */
        inline constexpr Runtime::TBusEventTopic<FConsoleOutputLine> Output = {
            .Name = "Console.Output",
        };

        /** @brief Empties the console view. */
        inline constexpr Runtime::TBusCommandTopic<FConsoleClear> Clear = {
            .Name = "Console.Clear",
        };

        /** @brief Opens or closes the console view. */
        inline constexpr Runtime::TBusCommandTopic<FConsoleToggle> Toggle = {
            .Name = "Console.Toggle",
        };

        /** @brief Validates and applies the Catppuccin flavor of the console view, then returns it. */
        inline constexpr Runtime::TBusRequestTopic<FConsoleThemeRequest, Script::TScriptResult<EConsoleTheme>> SetTheme = {
            .Name = "Console.SetTheme",
        };

        /** @brief Retained: the flavor the console view draws with. */
        inline constexpr Runtime::TBusEventTopic<FConsoleThemeChanged> ThemeChanged = {
            .Name      = "Console.ThemeChanged",
            .Retention = Runtime::EBusTopicRetention::Latest,
        };

        /** @brief Retained view state. */
        inline constexpr Runtime::TBusEventTopic<FConsoleVisibility> VisibilityChanged = {
            .Name      = "Console.VisibilityChanged",
            .Retention = Runtime::EBusTopicRetention::Latest,
        };

    } // namespace Console

} // namespace Topics

} // namespace Lumen
