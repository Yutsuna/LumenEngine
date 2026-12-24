/**
 * @file ScriptSchema.hpp
 * @brief Describes a marshalable type to a script user: names, types, defaults and what stays native.
 */

#pragma once

#include <Script/ScriptMarshal.hpp>
#include <Script/ScriptValue.hpp>

namespace Lumen
{

namespace Script
{

    /**
     * @brief The schema of TValue: { "Type" }, plus "Values" (enums), "Element" (arrays), "Optional", or
     *        "Fields" (reflected objects, each with its "Default" when it has one).
     * @details Shared interfaces read "native-only" (callables "Function"): a script cannot set them. A Parser::TPatch
     *          reads as the type it patches, every field "Optional": one left out keeps its current value, not its
     *          "Default".
     */
    template <CMarshalable TValue> [[nodiscard]] FValue DescribeType () noexcept;

} // namespace Script

} // namespace Lumen

#include "Inline/ScriptSchema.inl"
