/**
 * @file LuaFunction.hpp
 * @brief A script function seen from C++: what an engine callback or a subscription holds.
 */

#pragma once

#include <Core/CoreTypes.hpp>

#include <Lua/State/LuaState.hpp>

#include <Memory/SharedPtr.hpp>

#include <Script/ScriptValue.hpp>

namespace Lumen
{

namespace Lua
{

    /**
     * @class FLuaFunction
     * @brief A Lua function held in the registry of its state.
     * @details Calling it runs it under the call budget of the state. A call that fails disables the function: a broken
     *          per-frame callback must not fail (and log) every frame; the mod is reloaded to fix it.
     */
    class FLuaFunction final : public Script::ICallable
    {
    public:

        FLuaFunction ( TSharedPtr<FLuaStateLink> InLink, Int32 InReference ) noexcept;
        ~FLuaFunction () noexcept override;

        /**
         * @brief Takes a registry reference to the function at InIndex.
         * @return Empty when the reference could not be allocated (out of memory). Never raises.
         */
        [[nodiscard]] static TSharedPtr<FLuaFunction> Capture ( lua_State *InState, Int32 InIndex ) noexcept;

        [[nodiscard]] Script::TScriptResult<Script::FValue> Call ( TSpan<const Script::FValue> InArguments ) noexcept override;

        /** @brief The registry reference of the function. */
        [[nodiscard]] Int32 GetReference () const noexcept;

        /** @brief Whether the function lives in InState (it can then be handed back to Lua as itself). */
        [[nodiscard]] Bool BelongsTo ( const FLuaState &InState ) const noexcept;

    private:

        TSharedPtr<FLuaStateLink> Link;
        Int32 Reference = LUA_NOREF;
        Bool bDisabled  = false;
    };

} // namespace Lua

} // namespace Lumen
