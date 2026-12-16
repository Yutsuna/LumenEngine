/**
 * @file ServiceOwner.hpp
 * @brief Contract shared by every provider that holds state on behalf of a module.
 */

#pragma once

#include <String/String.hpp>

namespace Lumen
{

/**
 * @struct FServiceOwnerRelease
 * @brief Command payload releasing everything a provider holds for one module.
 */
struct FServiceOwnerRelease final
{
    FString Owner;
};

} // namespace Lumen
