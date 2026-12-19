/**
 * @file ReplService.hpp
 * @brief Script evaluation, file execution, completion and prompt services used by the developer console.
 */

#pragma once

#include <Core/CoreTypes.hpp>

#include <Engine/EngineBus.hpp>

#include <Script/ScriptError.hpp>
#include <Script/ScriptValue.hpp>

#include <String/String.hpp>

#include <Templates/Expected.hpp>
#include <Templates/Vector.hpp>

namespace Lumen
{

namespace Scripting
{

    /**
     * @struct FScriptExecuteRequest
     * @brief Runs a chunk in a loaded mod, the attached mod, or the console context.
     */
    struct FScriptExecuteRequest final
    {
        FString Mod; /**< Empty: the attached mod, else the console's own context. */
        FString Source;
        FString ChunkName  = "console";
        Bool bAsExpression = false;
    };

    /**
     * @struct FScriptExecuteReply
     * @brief What a chunk returned.
     */
    struct FScriptExecuteReply final
    {
        TVector<Script::FValue> Values;
    };

    using FScriptExecuteResult = TExpected<FScriptExecuteReply, Script::FScriptError>;

    /**
     * @struct FScriptRunFileRequest
     * @brief Runs a script file in the same target as FScriptExecuteRequest.
     */
    struct FScriptRunFileRequest final
    {
        FString Mod;
        FString File;
    };

    /**
     * @struct FScriptPrompt
     * @brief The prompt of the current REPL target.
     */
    struct FScriptPrompt final
    {
        FString Text;
    };

    /**
     * @struct FScriptLanguageInfo
     * @brief Public description of one registered script language.
     */
    struct FScriptLanguageInfo final
    {
        FString Name;
        TVector<FString> Extensions;
    };

    /**
     * @struct FScriptLanguageList
     * @brief Every registered script language.
     */
    struct FScriptLanguageList final
    {
        TVector<FScriptLanguageInfo> Languages;
    };

    /**
     * @struct FScriptEmptyQuery
     * @brief Payload of REPL requests that need no argument.
     */
    struct FScriptEmptyQuery final
    {
        /* */
    };

} // namespace Scripting

namespace Topics
{

    namespace Scripting
    {

        /** @brief Runs a chunk in a mod, the attached mod, or the persistent console context. */
        inline constexpr Runtime::TBusRequestTopic<::Lumen::Scripting::FScriptExecuteRequest,
                                                   ::Lumen::Scripting::FScriptExecuteResult>
            Execute = {
                .Name = "Scripting.Execute",
        };

        /** @brief Runs a file in the current REPL target. */
        inline constexpr Runtime::TBusRequestTopic<::Lumen::Scripting::FScriptRunFileRequest,
                                                   ::Lumen::Scripting::FScriptExecuteResult>
            RunFile = {
                .Name = "Scripting.RunFile",
        };

        /** @brief Completes Lua text against the API visible to the current REPL target. */
        inline constexpr Runtime::TBusRequestTopic<FString, TVector<FString>> Complete = {
            .Name = "Scripting.Complete",
        };

        /** @brief Returns the prompt of the current REPL target. */
        inline constexpr Runtime::TBusRequestTopic<::Lumen::Scripting::FScriptEmptyQuery, ::Lumen::Scripting::FScriptPrompt>
            GetPrompt = {
                .Name = "Scripting.GetPrompt",
        };

        /** @brief Lists the registered languages without exposing their native pointers. */
        inline constexpr Runtime::TBusRequestTopic<::Lumen::Scripting::FScriptEmptyQuery, ::Lumen::Scripting::FScriptLanguageList>
            ListLanguages = {
                .Name = "Scripting.ListLanguages",
        };

    } // namespace Scripting

} // namespace Topics

} // namespace Lumen
