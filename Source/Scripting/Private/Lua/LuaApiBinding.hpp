/**
 * @file LuaApiBinding.hpp
 * @brief The engine API as the global `Lumen`, generated from the script API, with no list of functions in the backend.
 */

#pragma once

#include <Core/CoreTypes.hpp>

#include <Lua/LuaCommon.hpp>

namespace Lumen
{

namespace Lua
{

    /**
     * @brief Installs `Lumen` in the state of the context.
     * @details `Lumen.<Namespace>.<Function>( payload )` calls a request or a command, `Lumen.<Namespace>.<Event>`
     *          is an object whose `Subscribe( function )` observes the event and returns a subscription (with
     *          `Unsubscribe` and `IsActive`). Both tables resolve on first use, so a topic a module registers later is
     *          reachable. A name the mod may not use, or that does not exist, is an error naming it. `Lumen.List` and
     *          `Lumen.Describe` explore the API; any other `Lumen.<Name>` is loaded as a script of the context's search
     *          roots (the standard library: `Lumen.Maths`).
     */
    Int32 InstallApiBinding ( lua_State *InState ) noexcept;

} // namespace Lua

} // namespace Lumen
