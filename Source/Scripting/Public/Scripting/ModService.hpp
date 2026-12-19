/**
 * @file ModService.hpp
 * @brief Mod lifecycle, inspection, attachment and permission services.
 */

#pragma once

#include <Core/CoreTypes.hpp>

#include <Engine/EngineBus.hpp>

#include <Script/ScriptError.hpp>

#include <String/String.hpp>

#include <Templates/Vector.hpp>

namespace Lumen
{

namespace Scripting
{

    /**
     * @enum EModState
     * @brief Where a known mod stands.
     */
    enum class EModState : UInt8
    {
        Unloaded,
        Loading,
        Loaded,
        Failed,
    };

    /**
     * @struct FModFailure
     * @brief A mod that failed to load, or whose script failed while it ran.
     */
    struct FModFailure final
    {
        FString Name;
        Script::FScriptError Error;
    };

    /**
     * @struct FAttachedMod
     * @brief The mod the console runs script in; an empty Name means the console context.
     */
    struct FAttachedMod final
    {
        FString Name;
        FString Language;
    };

    /**
     * @struct FModInfo
     * @brief Script-safe description of one installed mod.
     */
    struct FModInfo final
    {
        FString Name;
        FString Version;
        FString Language;
        FString Directory;
        EModState State = EModState::Unloaded;
        FString Problem;
        TVector<FString> Permissions;
    };

    /**
     * @struct FModIssue
     * @brief A directory whose mod descriptor could not be used.
     */
    struct FModIssue final
    {
        FString Directory;
        FString Message;
    };

    /**
     * @struct FModList
     * @brief Every installed mod and every unusable mod directory.
     */
    struct FModList final
    {
        TVector<FModInfo> Mods;
        TVector<FModIssue> Issues;
    };

    /**
     * @struct FModOperation
     * @brief Names affected by a lifecycle operation, including dependents.
     */
    struct FModOperation final
    {
        TVector<FString> Names;
    };

    /**
     * @struct FModDirectory
     * @brief The directory of an installed mod.
     */
    struct FModDirectory final
    {
        FString Path;
    };

    /**
     * @struct FModNameRequest
     * @brief Selects a mod by name.
     */
    struct FModNameRequest final
    {
        FString Name;
    };

    /**
     * @struct FModNewRequest
     * @brief Creates and loads a mod from the configured template.
     */
    struct FModNewRequest final
    {
        FString Name;
        FString Language;
    };

    /**
     * @struct FModGrantRequest
     * @brief Adds one session permission pattern to a mod.
     */
    struct FModGrantRequest final
    {
        FString Name;
        FString Pattern;
    };

    /**
     * @struct FModEmptyQuery
     * @brief Payload of mod requests that need no argument.
     */
    struct FModEmptyQuery final
    {
        /* */
    };

} // namespace Scripting

namespace Topics
{

    namespace Scripting
    {

        /** @brief A mod failed to load (the game goes on without it) or its script raised while running. */
        inline constexpr Runtime::TBusEventTopic<::Lumen::Scripting::FModFailure> ModFailed = {
            .Name = "Scripting.ModFailed",
        };

        /** @brief Retained: the mod the console runs script in. */
        inline constexpr Runtime::TBusEventTopic<::Lumen::Scripting::FAttachedMod> AttachedModChanged = {
            .Name      = "Scripting.AttachedModChanged",
            .Retention = Runtime::EBusTopicRetention::Latest,
        };

    } // namespace Scripting

    namespace Mod
    {

        /** @brief Lists installed mods and descriptor issues. */
        inline constexpr Runtime::TBusRequestTopic<::Lumen::Scripting::FModEmptyQuery, ::Lumen::Scripting::FModList> List = {
            .Name = "Mod.List",
        };

        /** @brief Creates and loads a mod from the configured template. */
        inline constexpr Runtime::TBusRequestTopic<::Lumen::Scripting::FModNewRequest,
                                                   Script::TScriptResult<::Lumen::Scripting::FModOperation>>
            New = {
                .Name = "Mod.New",
        };

        /** @brief Loads an installed mod. */
        inline constexpr Runtime::TBusRequestTopic<::Lumen::Scripting::FModNameRequest,
                                                   Script::TScriptResult<::Lumen::Scripting::FModOperation>>
            Load = {
                .Name = "Mod.Load",
        };

        /** @brief Unloads a mod and its dependents. */
        inline constexpr Runtime::TBusRequestTopic<::Lumen::Scripting::FModNameRequest,
                                                   Script::TScriptResult<::Lumen::Scripting::FModOperation>>
            Unload = {
                .Name = "Mod.Unload",
        };

        /** @brief Reloads a mod and its dependents. */
        inline constexpr Runtime::TBusRequestTopic<::Lumen::Scripting::FModNameRequest,
                                                   Script::TScriptResult<::Lumen::Scripting::FModOperation>>
            Reload = {
                .Name = "Mod.Reload",
        };

        /** @brief Returns the directory of an installed mod. */
        inline constexpr Runtime::TBusRequestTopic<::Lumen::Scripting::FModNameRequest,
                                                   Script::TScriptResult<::Lumen::Scripting::FModDirectory>>
            GetDirectory = {
                .Name = "Mod.GetDirectory",
        };

        /** @brief Runs subsequent console chunks in a running mod. */
        inline constexpr Runtime::TBusRequestTopic<::Lumen::Scripting::FModNameRequest,
                                                   Script::TScriptResult<::Lumen::Scripting::FAttachedMod>>
            Attach = {
                .Name = "Mod.Attach",
        };

        /** @brief Runs subsequent console chunks in the console context. */
        inline constexpr Runtime::TBusRequestTopic<::Lumen::Scripting::FModEmptyQuery,
                                                   Script::TScriptResult<::Lumen::Scripting::FAttachedMod>>
            Detach = {
                .Name = "Mod.Detach",
        };

        /** @brief Grants an API pattern until the engine stops. */
        inline constexpr Runtime::TBusRequestTopic<::Lumen::Scripting::FModGrantRequest, Script::TScriptResult<void>> Grant = {
            .Name = "Mod.Grant",
        };

    } // namespace Mod

} // namespace Topics

} // namespace Lumen
