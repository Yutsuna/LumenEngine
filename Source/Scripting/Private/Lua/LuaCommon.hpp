/**
 * @file LuaCommon.hpp
 * @brief What every part of the Lua backend shares: the C API, the error raised into a script and the context lookup.
 * @details **The longjmp rule.** Lua reports an error with a longjmp, which must never cross a C++ frame that holds an
 *          object with a destructor. Three disciplines keep that true:
 *          - a function Lua calls (a thunk) does its C++ work in an inner scope that returns a value, closes, and only
 *            then raises, so nothing with a destructor is alive when `lua_error` runs;
 *          - everything that can raise from C++ code (pushing a value, creating an object, taking a registry
 *            reference) runs as a C function under `lua_pcall`, so a failure comes back as a status;
 *          - the code that reads a value off the stack uses only calls that cannot raise.
 */

#pragma once

#include <Core/CoreTypes.hpp>

#include <Script/ScriptError.hpp>

#include <String/StringView.hpp>

#include <Templates/Array.hpp>

#include <lua.hpp>

namespace Lumen
{

namespace Lua
{

    class FLuaContext;

    /** @brief Registry keys of what the backend keeps for a state. */
    inline constexpr const AnsiChar *ErrorMetaKey        = "Lumen.Error";
    inline constexpr const AnsiChar *LoadedModulesKey    = "Lumen.Loaded";
    inline constexpr const AnsiChar *ObjectTypesKey      = "Lumen.ObjectTypes";
    inline constexpr const AnsiChar *CallableMetaKey     = "Lumen.Callable";
    inline constexpr const AnsiChar *SubscriptionMetaKey = "Lumen.Subscription";

    /** @brief Marks the userdata the backend creates: scripts cannot forge a userdata, so the tag is trusted. */
    enum class EBoxKind : UInt32
    {
        Object       = 0x4C554F31U,
        Callable     = 0x4C554331U,
        Subscription = 0x4C555331U,
    };

    /** @brief First member of every userdata box. */
    struct FBoxHeader
    {
        EBoxKind Kind;
    };

    /**
     * @struct FRaise
     * @brief An error ready to be raised: trivially destructible, so it can live across the point of the raise.
     */
    struct FRaise final
    {
        Script::EScriptErrorCode Code = Script::EScriptErrorCode::RuntimeError;
        USize Length                  = 0ULL;
        TArray<AnsiChar, 480U> Text;

        /** @brief Copies InMessage, truncated to what fits. */
        void Set ( Script::EScriptErrorCode InCode, FStringView InMessage ) noexcept;
        void Set ( const Script::FScriptError &InError ) noexcept;
    };

    /** @brief The context a state (or a coroutine of it) belongs to. */
    [[nodiscard]] FLuaContext &ContextOf ( lua_State *InState ) noexcept;

    /** @brief Records which context owns a main state. */
    void BindContext ( lua_State *InState, FLuaContext &InContext ) noexcept;

    /**
     * @brief Pushes the error object and raises it; never returns.
     * @details The object is a table `{ [1] = code, [2] = message, Code = name, Message = text }` with a `__tostring`,
     *          so a script that catches it with pcall can read it and print it.
     */
    Int32 Raise ( lua_State *InState, const FRaise &InError ) noexcept;

    /** @brief Creates the metatable of the error objects and the tables the backend keeps in the registry. */
    void CreateRegistryTables ( lua_State *InState ) noexcept;

    /**
     * @brief The message handler of every protected call: turns any error into an error object and adds the traceback.
     * @details Runs inside Lua at the moment of the error.
     */
    Int32 HandleError ( lua_State *InState ) noexcept;

    /** @brief Reads the error object (or plain string) at InIndex; the budget flags tell an out-of-memory apart. */
    [[nodiscard]] Script::FScriptError ReadError ( lua_State *InState, Int32 InIndex ) noexcept;

} // namespace Lua

} // namespace Lumen
