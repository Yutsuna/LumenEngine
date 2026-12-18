/**
 * @file LuaContext.hpp
 * @brief One isolated Lua environment: a state with its own globals, budgets and view of the script API.
 */

#pragma once

#include <Core/CoreTypes.hpp>

#include <Filesystem/IFileSystem.hpp>

#include <Lua/LuaCallable.hpp>
#include <Lua/LuaCommon.hpp>

#include <Memory/SharedPtr.hpp>
#include <Memory/Span.hpp>

#include <Script/ScriptValue.hpp>

#include <Scripting/ScriptApi.hpp>
#include <Scripting/ScriptLanguage.hpp>

#include <String/String.hpp>

#include <Templates/Vector.hpp>

namespace Lumen
{

namespace Lua
{

    class FLuaLanguage;

    /** @brief Memory accounting of one state: the allocator refuses what would pass the budget. */
    struct FLuaAllocator final
    {
        USize Limit    = 0ULL; /**< Zero is unlimited. */
        USize Used     = 0ULL;
        Bool bExceeded = false;
    };

    /** @brief Instruction accounting of one call into the state: the count hook spends it. */
    struct FLuaBudget final
    {
        UInt64 Limit     = 0ULL; /**< Zero is unlimited. */
        UInt64 Remaining = 0ULL;
        UInt64 Step      = 0ULL;  /**< Instructions between two hook calls. */
        Bool bExhausted  = false; /**< The budget ran out in the current call: no `pcall` may swallow what follows. */
    };

    /**
     * @class FLuaContext
     * @brief A Lua state, sandboxed, with the script API installed as the global `Lumen`.
     * @details Game thread only. Build it with FLuaLanguage::CreateContext. Destroying it closes the state: the
     *          objects, closures and subscriptions the script holds are released at that moment.
     */
    class FLuaContext final : public Scripting::IScriptContext
    {
    public:

        FLuaContext ( Scripting::FScriptContextDesc InDesc, FLuaLanguage &InLanguage ) noexcept;
        ~FLuaContext () noexcept override;

        FLuaContext ( const FLuaContext & )           = delete;
        FLuaContext &operator=( const FLuaContext & ) = delete;

        /** @brief Creates the state and opens the sandbox; call once, right after construction. */
        [[nodiscard]] Script::TScriptResult<void> Initialize () noexcept;

    public:

        [[nodiscard]] Script::TScriptResult<TVector<Script::FValue>> Execute ( FStringView InSource,
                                                                               FStringView InChunkName ) noexcept override;

        [[nodiscard]] Bool HasHook ( FStringView InName ) const noexcept override;

        [[nodiscard]] Script::TScriptResult<Script::FValue>
        CallHook ( FStringView InName, TSpan<const Script::FValue> InArguments ) noexcept override;

        [[nodiscard]] Script::TScriptResult<void> InstallApi ( TSharedRef<const Scripting::FScriptApi> InApi ) noexcept override;

    public:

        /** @brief Calls the function behind registry reference InReference. */
        [[nodiscard]] Script::TScriptResult<Script::FValue> CallReference ( Int32 InReference,
                                                                            TSpan<const Script::FValue> InArguments ) noexcept;

        /** @brief Drops a registry reference (never raises). */
        void Release ( Int32 InReference ) noexcept;

        [[nodiscard]] const TSharedPtr<FLuaContextLink> &GetLink () const noexcept;
        [[nodiscard]] const Scripting::FScriptApi *GetApi () const noexcept;
        [[nodiscard]] const Scripting::FScriptContextDesc &GetDesc () const noexcept;
        [[nodiscard]] Filesystem::IFileSystem &GetFileSystem () const noexcept;
        [[nodiscard]] FLuaLanguage &GetLanguage () const noexcept;
        [[nodiscard]] FLuaBudget &GetBudget () noexcept;

    private:

        class FCallScope;

        /** @brief Runs InFunction(InPayload) as a protected C function: the way every C++ to Lua call is made. */
        [[nodiscard]] Script::TScriptResult<void> RunProtected ( lua_CFunction InFunction, void *InPayload ) noexcept;

        /** @brief The failure a protected call ended with, read from the top of the stack. */
        [[nodiscard]] Script::FScriptError ReadFailure ( Int32 InStatus ) noexcept;

        Scripting::FScriptContextDesc Desc;
        FLuaLanguage &Language;
        FLuaAllocator Allocator;
        FLuaBudget Budget;
        UInt32 Depth = 0U;
        TSharedPtr<FLuaContextLink> Link;
        TSharedPtr<const Scripting::FScriptApi> Api;
        lua_State *State = nullptr;
    };

} // namespace Lua

} // namespace Lumen
