/**
 * @file NativeMaths.hpp
 * @brief Native Lumen.Maths table, bound to the C++ Lumen::Maths library.
 */

#pragma once

#include <Core/CoreTypes.hpp>

#include <lua.hpp>

namespace Lumen
{

namespace Lua
{

    /** @brief Sets Lumen.Maths on the Lumen table at InTableIndex (stack unchanged). */
    void InstallNativeMaths ( lua_State *InState, Int32 InLumenTableIndex ) noexcept;

} // namespace Lua

} // namespace Lumen
