/**
 * @file ServiceOwner.hpp
 * @brief Contract shared by every provider that holds state on behalf of a module.
 */

#pragma once

#include <Engine/EngineBusTopics.hpp>

#include <Errors/RuntimeError.hpp>

#include <String/String.hpp>
#include <String/StringView.hpp>

#include <RuntimeExport.hpp>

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

/**
 * @brief The module a registration is held for: what a later FServiceOwnerRelease names.
 * @return The caller; a caller-less request is refused, naming InTopicName, since nobody could release it.
 */
[[nodiscard]] RUNTIME_EXPORT Runtime::TRuntimeResult<FStringView>
RequireServiceOwner ( const Runtime::FBusRequestContext &InContext, FStringView InTopicName ) noexcept;

} // namespace Lumen
