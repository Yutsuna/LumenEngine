/**
 * @file LuaMemoryBudget.hpp
 * @brief The memory a state may use: its allocator refuses what would pass the limit.
 */

#pragma once

#include <Core/CoreTypes.hpp>

#include <Core/NonCopyable.hpp>
#include <Core/NonMovable.hpp>

#include <lua.hpp>

namespace Lumen
{

namespace Lua
{

    /**
     * @class FLuaMemoryBudget
     * @brief Accounts every byte of one state. Hand its allocator and itself to `lua_newstate`.
     */
    class FLuaMemoryBudget final : public FNonCopyable, public FNonMovable
    {
    public:

        /** @param InLimit Bytes the state may hold; zero is unlimited. */
        explicit FLuaMemoryBudget ( USize InLimit ) noexcept;

        /** @brief The `lua_Alloc` of the state; its user data is this budget. */
        [[nodiscard]] static lua_Alloc GetAllocator () noexcept;

        /** @brief Forgets that the limit was reached: a new call starts clean. */
        void Rearm () noexcept;

        [[nodiscard]] USize GetLimit () const noexcept;
        [[nodiscard]] Bool IsExceeded () const noexcept;

    private:

        [[nodiscard]] static void *Allocate ( void *InUserData, void *InBlock, USize InOldSize, USize InNewSize ) noexcept;

        USize Limit    = 0ULL;
        USize Used     = 0ULL;
        Bool bExceeded = false;
    };

} // namespace Lua

} // namespace Lumen
