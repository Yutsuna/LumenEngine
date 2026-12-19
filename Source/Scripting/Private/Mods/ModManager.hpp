/**
 * @file ModManager.hpp
 * @brief The mod system: what is installed, what runs, and when it reloads.
 */

#pragma once

#include <Core/CoreTypes.hpp>
#include <Core/NonCopyable.hpp>

#include <Engine/EngineBus.hpp>

#include <Filesystem/IFileSystem.hpp>

#include <Memory/Span.hpp>

#include <Mods/ModAttachment.hpp>
#include <Mods/ModCatalog.hpp>
#include <Mods/ModLoader.hpp>
#include <Mods/ModWatcher.hpp>

#include <ScriptContextFactory.hpp>

#include <Script/ScriptError.hpp>

#include <String/String.hpp>
#include <String/StringView.hpp>

#include <Templates/Vector.hpp>

namespace Lumen
{

namespace Scripting
{

    /**
     * @struct FModManagerSettings
     * @brief What the manager works with, resolved by its owner.
     */
    struct FModManagerSettings final
    {
        TVector<FString> ModRoots; /**< Searched in order; new mods are created in the first. */
        FString TemplateDirectory; /**< The directory `New` copies. */
        Float64 PollSeconds = 0.5; /**< Between two scans for changed files. */
        Bool bHotReload     = true;
        Bool bLoadOnStart   = true; /**< Load every mod found, at the first frame (the languages are registered by then). */
    };

    /**
     * @class FModManager
     * @brief Drives the mods: loads them at the first frame, calls their update, reloads the ones whose files change.
     * @details The catalog knows the mods, the loader starts and stops them, the watcher sees their files and the
     *          attachment is the console's choice; this class decides when each acts. Game thread only.
     */
    class FModManager final : public FNonCopyable
    {
    public:

        /** @brief Every reference must outlive the manager. */
        FModManager ( Runtime::FEngineBus &InBus,
                      Filesystem::IFileSystem &InFileSystem,
                      const FScriptContextFactory &InContexts,
                      FModManagerSettings InSettings ) noexcept;

    public:

        [[nodiscard]] FModCatalog &GetCatalog () noexcept;
        [[nodiscard]] FModLoader &GetLoader () noexcept;
        [[nodiscard]] FModAttachment &GetAttachment () noexcept;

        /** @brief `Frame.Update`: the first one loads the mods, the next ones update them and reload what changed. */
        void OnFrameUpdate ( const Runtime::FBusFrameTick &InTick ) noexcept;

        /** @brief Forgets everything; the mods themselves are detached by the engine. */
        void Shutdown () noexcept;

    public:

        /** @name Public mod operations. */
        /** @{ */
        [[nodiscard]] FModList List () const noexcept;
        [[nodiscard]] Script::TScriptResult<FModOperation> Load ( FStringView InName ) noexcept;
        [[nodiscard]] Script::TScriptResult<FModOperation> Unload ( FStringView InName ) noexcept;
        [[nodiscard]] Script::TScriptResult<FModOperation> Reload ( FStringView InName ) noexcept;
        [[nodiscard]] Script::TScriptResult<FModOperation> New ( FStringView InName, FStringView InLanguage ) noexcept;
        [[nodiscard]] Script::TScriptResult<FModDirectory> GetDirectory ( FStringView InName ) noexcept;
        [[nodiscard]] Script::TScriptResult<void> Grant ( FStringView InName, FStringView InPattern ) noexcept;
        /** @} */

    private:

        /** @brief Loads InNames and watches their files, whether they loaded or not: fixing one reloads it. */
        [[nodiscard]] TVector<FModFailure> LoadAndWatch ( TSpan<const FString> InNames ) noexcept;

        /** @brief LoadAndWatch for nobody in particular: the failures are reported. */
        void LoadAndReport ( TSpan<const FString> InNames ) noexcept;

        void LoadInstalled () noexcept;

        /** @brief Calls `OnUpdate( dt )` in every running mod; a failing one is reported once and silenced. */
        void UpdateMods ( Float64 InDeltaSeconds ) noexcept;

        void ReloadChanged ( Float64 InDeltaSeconds ) noexcept;

    private:

        Filesystem::IFileSystem &FileSystem;
        const FModManagerSettings Settings;
        FModCatalog Catalog;
        FModLoader Loader;
        FModWatcher Watcher;
        FModAttachment Attachment;
        Bool bLoadPending = false;
    };

} // namespace Scripting

} // namespace Lumen
