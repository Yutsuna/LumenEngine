/**
 * @file ScriptApi.hpp
 * @brief The engine as a script sees it: every scriptable bus topic under a namespace, behind permissions.
 */

#pragma once

#include <Core/CoreTypes.hpp>

#include <Engine/BusScriptCodec.hpp>
#include <Engine/EngineBus.hpp>

#include <Memory/SharedPtr.hpp>

#include <Script/ScriptError.hpp>
#include <Script/ScriptMarshal.hpp>
#include <Script/ScriptValue.hpp>

#include <Scripting/ScriptPermissions.hpp>

#include <String/String.hpp>
#include <String/StringView.hpp>

#include <Templates/Vector.hpp>

namespace Lumen
{

namespace Scripting
{

    /**
     * @struct FScriptApiEntry
     * @brief Describes a function of the API.
     */
    struct FScriptApiEntry final
    {
        FString QualifiedName;                           /**< The topic name: `Renderer.CreatePrimitive`. */
        FString Namespace;                               /**< Up to the first dot: `Renderer`. */
        FString Member;                                  /**< After it: `CreatePrimitive`. */
        const Runtime::FBusScriptCodec *Codec = nullptr; /**< Static storage; its Contract says how the entry is used. */
    };

    /**
     * @class FScriptApi
     * @brief Live view of the script API.
     * @details Game-thread confined, like the bus and the script contexts it serves: Grant mutates the permission
     *          list the const reads traverse, so one API must not be used from several threads.
     */
    class FScriptApi final
    {
    public:

        /**
         * @brief Binds the bus, caller identity and permissions this API answers for.
         * @param InBus The bus the topics live on; must outlive the API.
         * @param InCaller The module on whose behalf requests and subscriptions are made (a mod's module name).
         * @param InPermissions What may be seen and called.
         */
        FScriptApi ( Runtime::FEngineBus &InBus, FStringView InCaller, FScriptPermissions InPermissions ) noexcept;

    public:

        [[nodiscard]] FStringView GetCaller () const noexcept;
        [[nodiscard]] const FScriptPermissions &GetPermissions () const noexcept;

        /** @brief Allows one more pattern for the rest of this API's life (a session grant). */
        void Grant ( FString InPattern ) noexcept;

        /** @brief The namespaces holding at least one permitted function, sorted. */
        [[nodiscard]] TVector<FString> ListNamespaces () const noexcept;

        /** @brief Whether a live topic is in InNamespace, permitted or not: what may be used of it is for Find to say. */
        [[nodiscard]] Bool HasNamespace ( FStringView InNamespace ) const noexcept;

        /** @brief The permitted functions, sorted by name; only those of InNamespace when it is not empty. */
        [[nodiscard]] TVector<FScriptApiEntry> List ( FStringView InNamespace = {} ) const noexcept;

        /** @return The entry, `PermissionDenied` when the caller may not use it, `UnknownName` when no live topic has it. */
        [[nodiscard]] Script::TScriptResult<FScriptApiEntry> Find ( FStringView InQualifiedName ) const noexcept;

        /**
         * @brief Calls a request or command topic.
         * @return The reply of a request; null for a command. An event is `InvalidArguments`: subscribe to it.
         */
        [[nodiscard]] Script::TScriptResult<Script::FValue>
        Call ( FStringView InQualifiedName, const Script::FValue &InPayload, Script::FCallArena &InArena ) const noexcept;

        /** @brief Observes an event topic; destroying the subscription stops the callbacks. */
        [[nodiscard]] Script::TScriptResult<Runtime::FScriptSubscription>
        Subscribe ( FStringView InQualifiedName, TSharedPtr<Script::ICallable> InCallback ) const noexcept;

        /** @brief What the topic accepts, as Script::DescribeType describes its payload. */
        [[nodiscard]] Script::TScriptResult<Script::FValue> Describe ( FStringView InQualifiedName ) const noexcept;

        /**
         * @brief Gives back what the caller registered by name: console commands, input actions and their capture...
         * @details An engine module remembers the providers it registered with; a script calls them by name and nothing
         *          does. So every live owner-release command (FServiceOwnerRelease) is sent for the caller: a provider that
         *          holds nothing of it ignores it.
         */
        void ReleaseRegistrations () const noexcept;

    private:

        Runtime::FEngineBus *Bus = nullptr;
        FString Caller;
        FScriptPermissions Permissions;
    };

} // namespace Scripting

} // namespace Lumen
