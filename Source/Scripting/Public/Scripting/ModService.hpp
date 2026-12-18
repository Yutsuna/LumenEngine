/**
 * @file ModService.hpp
 * @brief Bus contract of the mod system: failures, the mod the console is attached to, and running a chunk in a mod.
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
     * @struct FModFailure
     * @brief A mod that could not be loaded, or whose script failed while it ran.
     */
    struct FModFailure final
    {
        FString Name; /**< The mod, not its module. */
        Script::FScriptError Error;
    };

    /**
     * @struct FAttachedMod
     * @brief The mod the console runs script in; an empty Name means none (the console's own context).
     */
    struct FAttachedMod final
    {
        FString Name;
        FString Language;
    };

    /**
     * @struct FModExecuteRequest
     * @brief Runs a chunk in the context of a loaded mod.
     */
    struct FModExecuteRequest final
    {
        FString Mod; /**< Empty: the attached mod, else the console's own context. */
        FString Source;
        FString ChunkName = "console";

        /** The chunk is what a person typed (IScriptContext::Evaluate): an expression gives its value. */
        Bool bAsExpression = false;
    };

    /**
     * @struct FModExecuteReply
     * @brief What the chunk returned.
     */
    struct FModExecuteReply final
    {
        TVector<Script::FValue> Values;
    };

    using FModExecuteResult = TExpected<FModExecuteReply, Script::FScriptError>;

} // namespace Scripting

namespace Topics
{

    namespace Scripting
    {

        /** @brief A mod failed to load (the game goes on without it) or its script raised while running. */
        inline constexpr Runtime::TBusEventTopic<::Lumen::Scripting::FModFailure> ModFailed = {
            .Name = "Scripting.ModFailed",
        };

        /** @brief Retained: the mod the console is attached to. */
        inline constexpr Runtime::TBusEventTopic<::Lumen::Scripting::FAttachedMod> AttachedModChanged = {
            .Name      = "Scripting.AttachedModChanged",
            .Retention = Runtime::EBusTopicRetention::Latest,
        };

        /** @brief Runs a chunk in a mod (or in the console's context when none is named or attached); `Unavailable` when the mod
         * is not running. */
        inline constexpr Runtime::TBusRequestTopic<::Lumen::Scripting::FModExecuteRequest, ::Lumen::Scripting::FModExecuteResult>
            ExecuteInMod = {
                .Name = "Scripting.ExecuteInMod",
        };

    } // namespace Scripting

} // namespace Topics

} // namespace Lumen
