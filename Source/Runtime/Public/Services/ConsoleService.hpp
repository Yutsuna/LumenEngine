/**
 * @file ConsoleService.hpp
 * @brief Developer console contract as topics: variables, commands and line execution.
 */

#pragma once

#include <Core/CoreTypes.hpp>
#include <Core/EnumFlags.hpp>

#include <Engine/EngineBus.hpp>
#include <Errors/RuntimeError.hpp>

#include <Memory/Span.hpp>

#include <Script/ScriptError.hpp>
#include <Script/ScriptMarshal.hpp>
#include <Script/ScriptValue.hpp>

#include <Services/ServiceOwner.hpp>

#include <String/String.hpp>
#include <String/StringView.hpp>

#include <Templates/Vector.hpp>

namespace Lumen
{

/**
 * @enum EConsoleFlags
 * @brief How the console treats one variable or command (bitmask).
 */
enum class EConsoleFlags : UInt8
{
    None  = 0U,
    Cheat = 1U << 0U, /**< Listed and usable only when the console enables cheats. */
};

LUMEN_ENUM_FLAGS( EConsoleFlags )

/* */

/**
 * @struct FConsoleVariableRegistration
 * @brief Console.RegisterVariable payload.
 */
struct FConsoleVariableRegistration final
{
    FStringView Name;
    FStringView Help;
    FStringView TypeName;
    EConsoleFlags Flags = EConsoleFlags::None;
    void *Context       = nullptr;

    Script::TScriptResult<Script::FValue> ( *Get )( void *InContext ) noexcept = nullptr;

    /** @brief Null for a read-only variable. */
    Script::TScriptResult<void> ( *Set )( void *InContext,
                                          const Script::FValue &InValue,
                                          Script::FCallArena &InArena ) noexcept = nullptr;

    /** @brief Appends the accepted values (enumerator names); null when they are not enumerable. */
    void ( *ListValues )( void *InContext, TVector<FString> &OutValues ) noexcept = nullptr;
};

/**
 * @struct FConsoleCommandRegistration
 * @brief Console.RegisterCommand payload; the command receives already-tokenized arguments.
 */
struct FConsoleCommandRegistration final
{
    FStringView Name;
    FStringView Help;
    FString Usage; /**< One line per argument with its type and default. */
    EConsoleFlags Flags = EConsoleFlags::None;
    void *Context       = nullptr;

    Script::TScriptResult<Script::FValue> ( *Execute )( void *InContext, TSpan<const FString> InArguments ) noexcept = nullptr;
};

/**
 * @enum EConsoleLineKind
 * @brief What one line of console output is.
 */
enum class EConsoleLineKind : UInt8
{
    Input,  /**< Echo of an executed line. */
    Result, /**< What a command or variable answered. */
    Error,
    Log,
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

        /** @brief Registers one variable for the calling module. */
        inline constexpr Runtime::TBusRequestTopic<FConsoleVariableRegistration, Runtime::TRuntimeResult<void>> RegisterVariable =
            {
                .Name = "Console.RegisterVariable",
        };

        /** @brief Registers one command for the calling module. */
        inline constexpr Runtime::TBusRequestTopic<FConsoleCommandRegistration, Runtime::TRuntimeResult<void>> RegisterCommand = {
            .Name = "Console.RegisterCommand",
        };

        /** @brief Releases every variable and command of the named module (sent on module stop). */
        inline constexpr Runtime::TBusCommandTopic<FServiceOwnerRelease> UnregisterOwner = {
            .Name = "Console.UnregisterOwner",
        };

        /** @brief Executes one console line and returns its printed answer. */
        inline constexpr Runtime::TBusRequestTopic<FString, Script::TScriptResult<FString>> Execute = {
            .Name = "Console.Execute",
        };

        /** @brief Every line the console appends, in order. */
        inline constexpr Runtime::TBusEventTopic<FConsoleOutputLine> Output = {
            .Name = "Console.Output",
        };

        /** @brief Empties the console view; sent by the `clear` command. */
        inline constexpr Runtime::TBusCommandTopic<FConsoleClear> Clear = {
            .Name = "Console.Clear",
        };

        /** @brief Opens or closes the console view. */
        inline constexpr Runtime::TBusCommandTopic<FConsoleToggle> Toggle = {
            .Name = "Console.Toggle",
        };

        /** @brief Retained view state. */
        inline constexpr Runtime::TBusEventTopic<FConsoleVisibility> VisibilityChanged = {
            .Name      = "Console.VisibilityChanged",
            .Retention = Runtime::EBusTopicRetention::Latest,
        };

    } // namespace Console

} // namespace Topics

} // namespace Lumen
