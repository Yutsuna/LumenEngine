/**
 * @file ConsoleRegistry.hpp
 * @brief The variables and commands modules registered, by name and owner.
 */

#pragma once

#include <Core/CoreTypes.hpp>

#include <Engine/Registry/OwnedRegistry.hpp>

#include <Errors/RuntimeError.hpp>

#include <Services/ConsoleService.hpp>

#include <String/String.hpp>
#include <String/StringView.hpp>

namespace Lumen
{

namespace DevConsole
{

    /**
     * @struct FConsoleVariable
     * @brief A registered variable; the registration's views are copied, its context stays the owner's.
     */
    struct FConsoleVariable final
    {
        FString Help;
        FString TypeName;
        EConsoleFlags Flags = EConsoleFlags::None;
        void *Context       = nullptr;

        Script::TScriptResult<Script::FValue> ( *Get )( void *InContext ) noexcept    = nullptr;
        Script::TScriptResult<void> ( *Set )( void *InContext,
                                              const Script::FValue &InValue,
                                              Script::FCallArena &InArena ) noexcept  = nullptr;
        void ( *ListValues )( void *InContext, TVector<FString> &OutValues ) noexcept = nullptr;
    };

    /**
     * @struct FConsoleCommand
     * @brief A registered command; the registration's views are copied, its context stays the owner's.
     */
    struct FConsoleCommand final
    {
        FString Help;
        FString Usage;
        EConsoleFlags Flags = EConsoleFlags::None;
        void *Context       = nullptr;

        Script::TScriptResult<Script::FValue> ( *Execute )( void *InContext,
                                                            TSpan<const FString> InArguments ) noexcept = nullptr;

        FString ( *GetPrompt )( void *InContext ) noexcept                                                   = nullptr;
        void ( *Complete )( void *InContext, FStringView InText, TVector<FString> &OutCompletions ) noexcept = nullptr;

        TSharedPtr<Script::ICallable> Script; /**< What Context points to, for a command registered by a script. */
    };

    /**
     * @class FConsoleRegistry
     * @brief Variables and commands share one namespace, compared case-insensitively.
     * @details Entries last as long as the module that registered them. Walking or calling entries
     *          happens inside a dispatch scope, so a callee may register or release meanwhile.
     */
    class FConsoleRegistry final
    {
    public:

        /**
         * @struct FDispatchScope
         * @brief Keeps both registries stable while entries are walked or called.
         */
        struct FDispatchScope final
        {
            Runtime::TOwnedRegistry<FConsoleVariable>::FDispatchScope Variables;
            Runtime::TOwnedRegistry<FConsoleCommand>::FDispatchScope Commands;
        };

        /** @brief Adds InRegistration for InOwner; a name already taken by anything else is a WiringError naming its owner. */
        [[nodiscard]] Runtime::TRuntimeResult<void>
        RegisterVariable ( FStringView InOwner, const FConsoleVariableRegistration &InRegistration ) noexcept;

        [[nodiscard]] Runtime::TRuntimeResult<void>
        RegisterCommand ( FStringView InOwner, const FConsoleCommandRegistration &InRegistration ) noexcept;

        [[nodiscard]] Runtime::TRuntimeResult<void> RegisterScriptCommand ( FStringView InOwner,
                                                                            const FConsoleScriptCommand &InCommand ) noexcept;

        void ReleaseOwner ( FStringView InOwner ) noexcept;

        [[nodiscard]] FConsoleVariable *FindVariable ( FStringView InName ) noexcept;
        [[nodiscard]] FConsoleCommand *FindCommand ( FStringView InName ) noexcept;

        /** @brief Visits ( Name, FConsoleVariable ) in registration order. */
        template <typename TCallback> void ForEachVariable ( TCallback &&InCallback ) noexcept;

        /** @brief Visits ( Name, FConsoleCommand ) in registration order. */
        template <typename TCallback> void ForEachCommand ( TCallback &&InCallback ) noexcept;

        /** @brief Visits ( Name, Entry ) of every variable then command whose flags pass InIsAllowed. */
        template <typename TIsAllowed, typename TCallback>
        void ForEachAllowed ( TIsAllowed &&InIsAllowed, TCallback &&InCallback ) noexcept;

        [[nodiscard]] FDispatchScope BeginDispatch () noexcept;

        void Clear () noexcept;

    private:

        [[nodiscard]] Runtime::TRuntimeResult<void>
        AddCommand ( FStringView InOwner, FStringView InName, FConsoleCommand InCommand ) noexcept;

        Runtime::TOwnedRegistry<FConsoleVariable> Variables;
        Runtime::TOwnedRegistry<FConsoleCommand> Commands;
    };

} // namespace DevConsole

} // namespace Lumen

#include "Inline/ConsoleRegistry.inl"
