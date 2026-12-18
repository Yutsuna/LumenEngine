/**
 * @file LuaCallable.hpp
 * @brief A script function seen from C++: what an engine callback or a subscription holds.
 */

#pragma once

#include <Core/CoreTypes.hpp>

#include <Memory/SharedPtr.hpp>

#include <Lua/LuaCommon.hpp>

#include <Script/ScriptValue.hpp>

namespace Lumen
{

namespace Lua
{

    /**
     * @struct FLuaContextLink
     * @brief How a callable finds its context: the context clears it before closing its state, so a callable that
     *        outlives its context (an engine subscription, a value kept by another mod) fails instead of crashing.
     */
    struct FLuaContextLink final
    {
        FLuaContext *Context = nullptr;
    };

    /**
     * @class FLuaCallable
     * @brief A Lua function held in the registry of its state.
     * @details Calling it runs it under the context's call budget. A call that fails disables the callable: a broken
     *          per-frame callback must not fail (and log) every frame; the mod is reloaded to fix it.
     */
    class FLuaCallable final : public Script::ICallable
    {
    public:

        FLuaCallable ( TSharedPtr<FLuaContextLink> InLink, Int32 InReference ) noexcept;
        ~FLuaCallable () noexcept override;

        [[nodiscard]] Script::TScriptResult<Script::FValue> Call ( TSpan<const Script::FValue> InArguments ) noexcept override;

        /** @brief The registry reference of the function. */
        [[nodiscard]] Int32 GetReference () const noexcept;

        /** @brief Whether the function lives in InContext (it can then be handed back to Lua as itself). */
        [[nodiscard]] Bool BelongsTo ( const FLuaContext &InContext ) const noexcept;

    private:

        TSharedPtr<FLuaContextLink> Link;
        Int32 Reference = LUA_NOREF;
        Bool bDisabled  = false;
    };

    /**
     * @brief Takes a registry reference to the function at InIndex.
     * @return Empty when the reference could not be allocated (out of memory).
     */
    [[nodiscard]] TSharedPtr<FLuaCallable> ReferenceFunction ( lua_State *InState, Int32 InIndex ) noexcept;

} // namespace Lua

} // namespace Lumen
