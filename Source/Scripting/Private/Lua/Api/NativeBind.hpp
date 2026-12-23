/**
 * @file NativeBind.hpp
 * @brief Declarative C++ function bindings for native tables under Lumen (in the spirit of PyMethodDef).
 */

#pragma once

#include <Core/CoreTypes.hpp>

#include <Memory/Span.hpp>

#include <Script/ScriptValue.hpp>

#include <String/StringView.hpp>

#include <lua.hpp>

namespace Lumen
{

namespace Lua
{

    /**
     * @struct FLuaNativeBinding
     * @brief One public Lua name paired with its C closure; bound with Bind<InFunction>( "Name" ).
     */
    struct FLuaNativeBinding final
    {
        FStringView Name;
        lua_CFunction Call = nullptr;
    };

    /**
     * @brief Pairs InFunction with InName. Arguments are read with ReadValue and Script::FromValue (strict),
     *        InFunction is called through Lumen::Invoke (free functions, static methods and member functions all
     *        work), the result crosses with Script::ToValue. Runs under ValueFunction (longjmp rule respected).
     */
    template <auto InFunction> [[nodiscard]] consteval FLuaNativeBinding Bind ( FStringView InName ) noexcept;

    /** @brief Trait giving FResult and the Lua-facing FArguments tuple (member functions take their object first). */
    template <typename TFunction> struct TNativeFunctionTraits;

    /** @brief Body behind a native FLuaNativeBinding::Call closure. */
    template <auto InFunction> struct TNativeFunction final
    {
        static Script::TScriptResult<Script::FValue> CallBody ( lua_State *InState ) noexcept;
    };

    /**
     * @brief Sets a library table named InName with every InFunctions entry as a field of the table at InTableIndex.
     * @details Leaves the stack unchanged on exit. Called from InstallApi (which runs under RunProtected).
     */
    void InstallNativeLibrary ( lua_State *InState,
                                Int32 InTableIndex,
                                TSpan<const FLuaNativeBinding> InFunctions,
                                FStringView InName ) noexcept;

} // namespace Lua

} // namespace Lumen

#include "Inline/NativeBind.inl"
