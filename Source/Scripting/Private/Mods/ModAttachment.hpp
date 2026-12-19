/**
 * @file ModAttachment.hpp
 * @brief The mod the console runs script in.
 */

#pragma once

#include <Core/NonCopyable.hpp>

#include <Engine/EngineBus.hpp>

#include <Memory/Span.hpp>

#include <Mods/ModCatalog.hpp>

#include <Script/ScriptError.hpp>

#include <String/String.hpp>
#include <String/StringView.hpp>

namespace Lumen
{

namespace Scripting
{

    /**
     * @class FModAttachment
     * @brief Remembers the mod chosen with `Mod.Attach` and announces it on `Scripting.AttachedModChanged`.
     * @details It is kept while the mod reloads, so an edited mod stays attached, and ends when the mod is unloaded.
     */
    class FModAttachment final : public FNonCopyable
    {
    public:

        /** @brief Both references must outlive the attachment. */
        FModAttachment ( Runtime::FEngineBus &InBus, FModCatalog &InCatalog ) noexcept;

        /** @brief Attaches a running mod and returns the new attachment. */
        [[nodiscard]] Script::TScriptResult<FAttachedMod> Attach ( FStringView InName ) noexcept;

        /** @brief Goes back to the console's own context and returns the empty attachment. */
        [[nodiscard]] Script::TScriptResult<FAttachedMod> Detach () noexcept;

        /** @brief Detaches when the attached mod is one of InNames. */
        void OnUnloaded ( TSpan<const FString> InNames ) noexcept;

        /** @return The attached mod, running or not; null when there is none. */
        [[nodiscard]] const FModEntry *Get () const noexcept;

    private:

        void Publish () const noexcept;

        Runtime::FEngineBus &Bus;
        FModCatalog &Catalog;
        FString Name;
    };

} // namespace Scripting

} // namespace Lumen
