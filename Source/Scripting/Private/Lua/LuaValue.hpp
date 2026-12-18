/**
 * @file LuaValue.hpp
 * @brief The one conversion between `Script::FValue` and Lua values, and the userdata that carry C++ entities.
 */

#pragma once

#include <Core/CoreTypes.hpp>

#include <Engine/BusScriptCodec.hpp>

#include <Lua/LuaCommon.hpp>

#include <Memory/SharedPtr.hpp>
#include <Memory/UniquePtr.hpp>

#include <Script/ScriptValue.hpp>

#include <Templates/Vector.hpp>

namespace Lumen
{

namespace Lua
{

    /** @brief What a value that has no script form becomes when read off the stack. */
    enum class EReadMode : UInt8
    {
        Strict,  /**< A failure: arguments the engine will interpret. */
        Lenient, /**< A string describing it: results echoed back to a person. */
    };

    /** @brief A C++ object (a lease, an actor reference) held by a script. */
    struct FObjectBox final
    {
        FBoxHeader Header{ EBoxKind::Object };
        TSharedPtr<Script::FScriptObject> Object;
    };

    /** @brief A C++ callable held by a script; calling the userdata calls it. */
    struct FCallableBox final
    {
        FBoxHeader Header{ EBoxKind::Callable };
        TSharedPtr<Script::ICallable> Callable;
    };

    /** @brief A by-name event subscription held by a script. */
    struct FSubscriptionBox final
    {
        FBoxHeader Header{ EBoxKind::Subscription };
        TUniquePtr<Runtime::FScriptSubscription> Subscription;
    };

    /** @brief The box at InIndex when it is one of the backend's userdata of kind InKind; null otherwise. Never raises. */
    [[nodiscard]] void *FindBox ( lua_State *InState, Int32 InIndex, EBoxKind InKind ) noexcept;

    /**
     * @brief Reads the Lua value at InIndex.
     * @details Nil is null, booleans and numbers keep their kind (a float with an integral value is an integer: Lua
     *          computes `3.0` where a field wants a count), a sequence is an array, a table of string keys is an
     *          object, an empty table is an empty object. Functions become callables, userdata objects and callables
     *          travel as they are. Never raises, so it is safe under live C++ objects.
     */
    [[nodiscard]] Script::TScriptResult<Script::FValue>
    ReadValue ( lua_State *InState, Int32 InIndex, EReadMode InMode ) noexcept;

    /** @brief Reads the stack from InFirst to the top as call arguments (strict); the failure names the argument. */
    [[nodiscard]] Script::TScriptResult<TVector<Script::FValue>> ReadArguments ( lua_State *InState, Int32 InFirst ) noexcept;

    /** @brief Pushes InValue. Raises on out-of-memory: call it only from a protected C function. */
    void PushValue ( lua_State *InState, const Script::FValue &InValue ) noexcept;

    /** @brief PushValue under pcall: false, with the failure in OutError, leaves nothing on the stack. */
    [[nodiscard]] Bool PushProtected ( lua_State *InState, const Script::FValue &InValue, FRaise &OutError ) noexcept;

    /** @brief Pushes a subscription userdata under pcall; on success the subscription was moved into it. */
    [[nodiscard]] Bool PushSubscriptionProtected ( lua_State *InState,
                                                   TUniquePtr<Runtime::FScriptSubscription> &InOutSubscription,
                                                   FRaise &OutError ) noexcept;

    /** @brief Creates the metatables of the callable and subscription userdata. Call once per state. */
    void CreateBoxMetatables ( lua_State *InState ) noexcept;

} // namespace Lua

} // namespace Lumen
