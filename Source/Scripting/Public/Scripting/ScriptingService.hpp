/**
 * @file ScriptingService.hpp
 * @brief The scripting topics: registering a language and finding one.
 */

#pragma once

#include <Core/CoreTypes.hpp>

#include <Engine/EngineBus.hpp>

#include <Errors/RuntimeError.hpp>

#include <Scripting/ScriptLanguage.hpp>

#include <Services/ServiceOwner.hpp>

#include <String/String.hpp>

#include <Templates/Expected.hpp>

namespace Lumen
{

namespace Scripting
{

    /**
     * @struct FScriptLanguageRegistration
     * @brief Payload of Scripting.RegisterLanguage: a language the registering module owns and keeps alive until it stops.
     */
    struct FScriptLanguageRegistration final
    {
        IScriptLanguage *Language = nullptr;
    };

    /**
     * @struct FScriptLanguageQuery
     * @brief Payload of Scripting.FindLanguage: by name, else by file extension.
     */
    struct FScriptLanguageQuery final
    {
        FString Name;      /**< Case-insensitive: `lua`. */
        FString Extension; /**< With its dot, case-insensitive: `.lua`. Ignored when Name is set. */
    };

    /**
     * @struct FScriptLanguageRef
     * @brief A registered language, borrowed: valid until the module that registered it stops.
     */
    struct FScriptLanguageRef final
    {
        IScriptLanguage *Language = nullptr;
    };

    using FScriptLanguageResult = TExpected<FScriptLanguageRef, Runtime::FRuntimeError>;

} // namespace Scripting

namespace Topics
{

    /**
     * @namespace Scripting
     * @brief Scripting topics.
     */
    namespace Scripting
    {

        /** @brief Registers one language for the calling module; a taken name or extension is refused. */
        inline constexpr Runtime::TBusRequestTopic<::Lumen::Scripting::FScriptLanguageRegistration, Runtime::TRuntimeResult<void>>
            RegisterLanguage = {
                .Name = "Scripting.RegisterLanguage",
        };

        /** @brief Releases every language of the named module (sent on module stop). */
        inline constexpr Runtime::TBusCommandTopic<FServiceOwnerRelease> UnregisterOwner = {
            .Name = "Scripting.UnregisterOwner",
        };

        /** @brief The language called Name, else the one owning Extension; `UnknownName` otherwise. */
        inline constexpr Runtime::TBusRequestTopic<::Lumen::Scripting::FScriptLanguageQuery,
                                                   ::Lumen::Scripting::FScriptLanguageResult>
            FindLanguage = {
                .Name = "Scripting.FindLanguage",
        };

    } // namespace Scripting

} // namespace Topics

} // namespace Lumen
