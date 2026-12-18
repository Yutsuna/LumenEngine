/**
 * @file LuaMemoryBudget.cpp
 * @brief Memory accounting of one Lua state.
 */

#include <Lua/State/LuaMemoryBudget.hpp>

#include <cstdlib>

/**
 * Public
 */

Lumen::Lua::FLuaMemoryBudget::FLuaMemoryBudget ( const USize InLimit ) noexcept : Limit( InLimit )
{
    /* */
}

/* */

lua_Alloc Lumen::Lua::FLuaMemoryBudget::GetAllocator () noexcept
{
    return &FLuaMemoryBudget::Allocate;
}

/* */

void Lumen::Lua::FLuaMemoryBudget::Rearm () noexcept
{
    bExceeded = false;
}

/* */

Lumen::USize Lumen::Lua::FLuaMemoryBudget::GetLimit () const noexcept
{
    return Limit;
}

/* */

Lumen::Bool Lumen::Lua::FLuaMemoryBudget::IsExceeded () const noexcept
{
    return bExceeded;
}

/**
 * Private
 */

void *Lumen::Lua::FLuaMemoryBudget::Allocate ( void *const InUserData,
                                               void *const InBlock,
                                               const USize InOldSize,
                                               const USize InNewSize ) noexcept
{
    auto &Budget = *static_cast<FLuaMemoryBudget *>( InUserData );

    /** INFO: When InBlock is null, InOldSize is not a size but the type of the object being created. */
    const USize Old = InBlock != nullptr ? InOldSize : 0ULL;
    if ( InNewSize == 0ULL )
    {
        std::free( InBlock );
        Budget.Used -= Old;
        return nullptr;
    }
    if ( InNewSize > Old and Budget.Limit != 0ULL and Budget.Used + ( InNewSize - Old ) > Budget.Limit )
    {
        Budget.bExceeded = true;
        return nullptr;
    }
    void *const Grown = std::realloc( InBlock, InNewSize );
    if ( Grown != nullptr )
    {
        Budget.Used = Budget.Used - Old + InNewSize;
    }
    return Grown;
}
