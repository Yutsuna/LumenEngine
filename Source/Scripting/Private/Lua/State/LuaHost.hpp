/**
 * @file LuaHost.hpp
 * @brief What a Lua state needs from whoever owns it: the narrow seam between the backend and its context.
 */

#pragma once

#include <Core/CoreTypes.hpp>

#include <Filesystem/IFileSystem.hpp>

#include <Scripting/ScriptApi.hpp>
#include <Scripting/ScriptLanguage.hpp>

#include <String/StringView.hpp>

namespace Lumen
{

namespace Lua
{

    /**
     * @class ILuaHost
     * @brief The owner of a Lua state, as the libraries of the sandbox and the API binding see it.
     * @details Nothing below the context depends on the context itself: a library asks the host.
     */
    class ILuaHost
    {
    public:

        virtual ~ILuaHost () noexcept = default;

        [[nodiscard]] virtual const Scripting::FScriptContextDesc &GetDesc () const noexcept = 0;

        /** @brief Where `require` reads script modules from. */
        [[nodiscard]] virtual Filesystem::IFileSystem &GetFileSystem () const noexcept = 0;

        /** @brief The engine API of the context; null until it is installed. */
        [[nodiscard]] virtual const Scripting::FScriptApi *GetApi () const noexcept = 0;

        /** @brief Delivers one line printed by a script. */
        virtual void Print ( FStringView InLine ) const noexcept = 0;
    };

} // namespace Lua

} // namespace Lumen
