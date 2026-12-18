/**
 * @file ScriptLanguageCatalog.hpp
 * @brief The languages modules registered, by name and file extension.
 */

#pragma once

#include <Core/CoreTypes.hpp>

#include <Engine/Registry/OwnedRegistry.hpp>

#include <Errors/RuntimeError.hpp>

#include <Scripting/ScriptLanguage.hpp>

#include <String/StringView.hpp>

#include <Templates/Vector.hpp>

namespace Lumen
{

namespace Scripting
{

    /**
     * @class FScriptLanguageCatalog
     * @brief Languages held on behalf of the modules that registered them.
     * @details Names and extensions compare case-insensitively and are each held by one language. Registering the
     *          same language object again from another module shares the entry; anything else under a held name or
     *          extension is refused, naming the holder. The language itself stays the registering module's.
     */
    class FScriptLanguageCatalog final
    {
    public:

        [[nodiscard]] Runtime::TRuntimeResult<void> Register ( IScriptLanguage &InLanguage, FStringView InOwner ) noexcept;

        /** @brief Drops every registration of InOwner; languages left without a holder disappear. */
        void ReleaseOwner ( FStringView InOwner ) noexcept;

        /** @brief Forgets every language, whoever registered it. */
        void Clear () noexcept;

        [[nodiscard]] IScriptLanguage *FindByName ( FStringView InName ) noexcept;
        [[nodiscard]] IScriptLanguage *FindByExtension ( FStringView InExtension ) noexcept;

        /** @brief The languages in registration order. */
        [[nodiscard]] TVector<IScriptLanguage *> List () noexcept;

    private:

        Runtime::TOwnedRegistry<IScriptLanguage *> Languages;
    };

} // namespace Scripting

} // namespace Lumen
