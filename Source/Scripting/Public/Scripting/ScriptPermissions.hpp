/**
 * @file ScriptPermissions.hpp
 * @brief What one script context may call: wildcard patterns over qualified API names.
 */

#pragma once

#include <Core/CoreTypes.hpp>

#include <Script/ScriptError.hpp>

#include <String/String.hpp>
#include <String/StringView.hpp>

#include <Templates/Vector.hpp>

namespace Lumen
{

namespace Scripting
{

    /**
     * @struct FScriptPermissions
     * @brief Wildcard patterns (`*`, `?`) over qualified names such as `World.Create`; nothing is allowed by default.
     * @details Patterns match the whole name and are case-sensitive. The single place that enforces them is
     *          FScriptApi, so a language backend never checks a permission itself.
     */
    struct FScriptPermissions final
    {
        TVector<FString> Allow;

        /** @brief Permissions of trusted contexts (the developer console): every name is allowed. */
        [[nodiscard]] static FScriptPermissions AllowEverything () noexcept;

        [[nodiscard]] Bool IsAllowed ( FStringView InQualifiedName ) const noexcept;

        /** @return PermissionDenied naming InQualifiedName, the granted patterns and a pattern that would allow it. */
        [[nodiscard]] Script::TScriptResult<void> Require ( FStringView InQualifiedName ) const noexcept;
    };

} // namespace Scripting

} // namespace Lumen
