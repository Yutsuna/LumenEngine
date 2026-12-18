/**
 * @file ConsoleBusCommands.hpp
 * @brief `call`, `handles` and `release`: the engine, driven through its bus topics.
 */

#pragma once

#include <Core/CoreTypes.hpp>

#include <Console/Commands/ConsoleNoArguments.hpp>
#include <Console/ConsoleHandles.hpp>
#include <Console/ConsoleRegistrar.hpp>

#include <Engine/EngineBus.hpp>
#include <Errors/RuntimeError.hpp>

#include <Script/ScriptError.hpp>

#include <String/String.hpp>
#include <String/StringView.hpp>

namespace Lumen
{

namespace DevConsole
{

    /**
     * @struct FCallArguments
     * @brief Arguments of `call`.
     */
    struct FCallArguments final
    {
        FString Topic;   /**< A request or command topic, any case (Renderer.CreatePrimitive). */
        FString Payload; /**< A JSON literal; "#3" inside it names an object kept by an earlier call. Empty: all defaults. */
    };

    /**
     * @struct FReleaseArguments
     * @brief Arguments of `release`.
     */
    struct FReleaseArguments final
    {
        FString Handle; /**< "#3", as printed by `call` or `handles`. */
    };

    /**
     * @class FConsoleBusCommands
     * @brief Registers `call`, `handles` and `release`.
     * @details A request returns a document; an object in it (a lease, a world…) is kept under a name
     *          such as "#3", which stays valid in later calls until `release`d.
     */
    class FConsoleBusCommands final
    {
    public:

        /** @param InOwner The module name the requests are issued as; it must outlive the commands. */
        FConsoleBusCommands ( Runtime::FEngineBus &InBus, FStringView InOwner ) noexcept;

        [[nodiscard]] Runtime::TRuntimeResult<void> Register ( Runtime::FConsoleRegistrar &InConsole ) noexcept;

        /** @brief Drops every kept object; called when the console stops. */
        void ReleaseAll () noexcept;

    private:

        [[nodiscard]] Script::TScriptResult<FString> OnCall ( const FCallArguments &InArguments ) noexcept;
        [[nodiscard]] Script::TScriptResult<FString> OnHandles ( const FNoArguments &InArguments ) noexcept;
        [[nodiscard]] Script::TScriptResult<FString> OnRelease ( const FReleaseArguments &InArguments ) noexcept;

        Runtime::FEngineBus &Bus;
        FStringView Owner;
        FConsoleHandleTable Handles;
    };

} // namespace DevConsole

} // namespace Lumen
