/**
 * @file LuaContext.hpp
 * @brief One isolated Lua environment: a state with its own globals, budgets and view of the script API.
 */

#pragma once

#include <Core/CoreTypes.hpp>

#include <Lua/State/LuaHost.hpp>
#include <Lua/State/LuaState.hpp>

#include <Memory/SharedPtr.hpp>
#include <Memory/Span.hpp>

#include <Script/ScriptValue.hpp>

#include <Scripting/ScriptApi.hpp>
#include <Scripting/ScriptLanguage.hpp>

#include <String/StringView.hpp>

#include <Templates/Vector.hpp>

namespace Lumen
{

namespace Lua
{

    class FLuaLanguage;

    /**
     * @class FLuaContext
     * @brief A Lua state, sandboxed, with the script API installed as the global `Lumen`.
     * @details Game thread only. Build it with FLuaLanguage::CreateContext. Destroying it closes the state: the
     *          objects, closures and subscriptions the script holds are released at that moment. It is the host of its
     *          state: what the libraries of the sandbox ask for (roots, file system, output, API) it answers.
     */
    class FLuaContext final : public Scripting::IScriptContext, public ILuaHost
    {
    public:

        FLuaContext ( Scripting::FScriptContextDesc InDesc, FLuaLanguage &InLanguage ) noexcept;

        /** @brief Creates the state and opens the sandbox; call once, right after construction. */
        [[nodiscard]] Script::TScriptResult<void> Initialize () noexcept;

        /** @name IScriptContext */
        /** @{ */

        [[nodiscard]] Script::TScriptResult<TVector<Script::FValue>> Execute ( FStringView InSource,
                                                                               FStringView InChunkName ) noexcept override;

        [[nodiscard]] Script::TScriptResult<TVector<Script::FValue>> Evaluate ( FStringView InSource,
                                                                                FStringView InChunkName ) noexcept override;

        [[nodiscard]] Bool HasHook ( FStringView InName ) const noexcept override;

        [[nodiscard]] Script::TScriptResult<Script::FValue>
        CallHook ( FStringView InName, TSpan<const Script::FValue> InArguments ) noexcept override;

        [[nodiscard]] Script::TScriptResult<void> InstallApi ( TSharedRef<const Scripting::FScriptApi> InApi ) noexcept override;

        /** @} */

        /** @name ILuaHost */
        /** @{ */

        [[nodiscard]] const Scripting::FScriptContextDesc &GetDesc () const noexcept override;
        [[nodiscard]] Filesystem::IFileSystem &GetFileSystem () const noexcept override;
        [[nodiscard]] const Scripting::FScriptApi *GetApi () const noexcept override;
        void Print ( FStringView InLine ) const noexcept override;

        /** @} */

    private:

        /** @brief Compiles InSource (as `return InSource` first when bAsExpression and that compiles) and runs it. */
        [[nodiscard]] Script::TScriptResult<TVector<Script::FValue>>
        Run ( FStringView InSource, FStringView InChunkName, Bool bInAsExpression ) noexcept;

        Scripting::FScriptContextDesc Desc;
        FLuaLanguage &Language;
        TSharedPtr<const Scripting::FScriptApi> Api;
        mutable FLuaState State; /**< Declared last: closed first, while the rest of the context is still alive. */
    };

} // namespace Lua

} // namespace Lumen
