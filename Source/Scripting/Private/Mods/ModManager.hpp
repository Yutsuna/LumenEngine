/**
 * @file ModManager.hpp
 * @brief Finds, loads, reloads and unloads mods, and keeps the console's view of them.
 */

#pragma once

#include <Core/CoreTypes.hpp>
#include <Core/NonCopyable.hpp>

#include <Engine/EngineBus.hpp>

#include <Filesystem/FileWatcher.hpp>
#include <Filesystem/IFileSystem.hpp>
#include <Filesystem/Path.hpp>

#include <Memory/SharedPtr.hpp>

#include <Mods/ModDiscovery.hpp>
#include <Mods/ModInstance.hpp>

#include <ScriptLanguageCatalog.hpp>

#include <Script/ScriptError.hpp>

#include <Scripting/ModDescriptor.hpp>
#include <Scripting/ModService.hpp>

#include <Services/EngineModuleService.hpp>

#include <String/String.hpp>
#include <String/StringView.hpp>

#include <Templates/Queue.hpp>
#include <Templates/Vector.hpp>

namespace Lumen
{

namespace Scripting
{

    /**
     * @enum EModState
     * @brief Where a known mod stands. `Loading` lasts until the engine has started (or refused) its module.
     */
    enum class EModState : UInt8
    {
        Unloaded,
        Loading,
        Loaded,
        Failed,
    };

    /**
     * @struct FModManagerSettings
     * @brief What the manager works with, resolved by its owner.
     */
    struct FModManagerSettings final
    {
        TVector<FString> ModRoots;   /**< Searched in order; new mods are created in the first. */
        FString TemplateDirectory;   /**< The directory `New` copies. */
        FString StdLibraryDirectory; /**< Offered to every context as a search root when it exists. */
        UInt64 InstructionBudget = 0ULL;
        UInt64 MemoryBudgetBytes = 0ULL;
        Float64 PollSeconds      = 0.5; /**< Between two scans for changed files. */
        Bool bHotReload          = true;
        Bool bLoadOnStart        = true; /**< Load every mod found, at the first frame (the languages are registered by then). */
    };

    /**
     * @struct FModSummary
     * @brief One known mod, as the console lists it.
     */
    struct FModSummary final
    {
        FString Name;
        FString Version;
        FString Language;
        FString Directory;
        FString Problem; /**< Why it is not running; empty otherwise. */
        TVector<FString> Capabilities;
        EModState State = EModState::Unloaded;
    };

    /**
     * @class FModManager
     * @brief The mod system of one engine: a catalogue of installed mods and their lifecycle.
     * @details A mod runs as an engine module attached live (`Engine.AttachModule`), so loading, unloading and reloading
     *          are requests applied at a frame boundary, and what comes back (attached, detached, refused) arrives on
     *          the `Engine.Module*` events the owner forwards to the On... methods. Game thread only.
     */
    class FModManager final : public FNonCopyable
    {
    public:

        FModManager ( Runtime::FEngineBus &InBus,
                      Filesystem::IFileSystem &InFileSystem,
                      FScriptLanguageCatalog &InLanguages,
                      FModManagerSettings InSettings ) noexcept;

    public:

        /** @brief Rescans the roots: new mods are known, a mod that is not running takes its descriptor again. */
        void Discover () noexcept;

        /** @brief Called every frame: the first call loads the mods, later ones look for changed files. */
        void Tick ( Float64 InDeltaSeconds ) noexcept;

        [[nodiscard]] TVector<FModSummary> List () const noexcept;

        /** @brief The directories whose `mod.toml` could not be used, with the reason. */
        [[nodiscard]] const TVector<FModDiscoveryIssue> &GetIssues () const noexcept;

        /** @name Console operations: each returns the sentence the console prints. */
        /** @{ */
        [[nodiscard]] Script::TScriptResult<FString> Load ( FStringView InName ) noexcept;
        [[nodiscard]] Script::TScriptResult<FString> Unload ( FStringView InName ) noexcept;
        [[nodiscard]] Script::TScriptResult<FString> Reload ( FStringView InName ) noexcept;
        [[nodiscard]] Script::TScriptResult<FString> New ( FStringView InName, FStringView InLanguage ) noexcept;
        [[nodiscard]] Script::TScriptResult<FString> Open ( FStringView InName ) const noexcept;
        [[nodiscard]] Script::TScriptResult<FString> Attach ( FStringView InName ) noexcept;
        [[nodiscard]] Script::TScriptResult<FString> Detach () noexcept;
        [[nodiscard]] Script::TScriptResult<FString> Grant ( FStringView InName, FStringView InPattern ) noexcept;
        /** @} */

        /** @brief The mod the console runs script in (`mod.attach`); empty name when none. */
        [[nodiscard]] FAttachedMod GetAttached () const noexcept;

        /** @brief The API of the attached mod while it runs: what its script may use; null otherwise. */
        [[nodiscard]] TSharedPtr<const FScriptApi> GetAttachedApi () const noexcept;

        /** @brief Runs a chunk in the mod named by the request, or in the attached one. */
        [[nodiscard]] FModExecuteResult Execute ( const FModExecuteRequest &InRequest ) noexcept;

        /** @brief Forgets everything; the mods themselves are detached by the engine. */
        void Shutdown () noexcept;

    public:

        /** @name Outcomes of the requests, from the `Engine.Module*` and `Scripting.ModFailed` events. */
        /** @{ */
        void OnModuleAttached ( const FEngineModuleRef &InModule ) noexcept;
        void OnModuleDetached ( const FEngineModuleRef &InModule ) noexcept;
        void OnModuleAttachFailed ( const FEngineModuleFailure &InFailure ) noexcept;
        void OnModFailed ( const FModFailure &InFailure ) noexcept;
        /** @} */

    private:

        struct FEntry final
        {
            FModDescriptor Descriptor;
            Filesystem::FPath Directory;
            EModState State = EModState::Unloaded;
            FString Problem;
            TSharedPtr<FModInstance> Instance;
            TQueue<TSharedPtr<FModInstance>> PendingAttaches; /**< Queued attaches waiting for their engine event, in order. */
            TVector<FString> SessionGrants;                   /**< Patterns granted with `Grant`, kept across reloads. */
        };

    private:

        [[nodiscard]] FEntry *FindEntry ( FStringView InName ) noexcept;
        [[nodiscard]] const FEntry *FindEntry ( FStringView InName ) const noexcept;
        [[nodiscard]] FEntry *FindEntryByModule ( FStringView InModuleName ) noexcept;
        [[nodiscard]] FEntry *FindEntryOwning ( const Filesystem::FPath &InFile ) noexcept;

        [[nodiscard]] static Bool IsRunning ( const FEntry &InEntry ) noexcept;

        [[nodiscard]] TVector<FModDescriptor> Describe () const noexcept;

        /** @brief InNames sorted dependencies first; the mods that cannot load come last. */
        [[nodiscard]] TVector<FString> InLoadOrder ( const TVector<FString> &InNames ) const noexcept;

        /** @brief InRoots and every mod depending on one of them, directly or not, dependencies first. */
        [[nodiscard]] TVector<FString> DependentClosure ( const TVector<FString> &InRoots ) const noexcept;

        /** @brief Reads the descriptor again from the entry's directory; on failure the entry is `Failed`. */
        [[nodiscard]] Script::TScriptResult<void> Refresh ( FEntry &InEntry ) noexcept;

        /** @brief Creates the instance and queues the attach; on failure the entry is `Failed` and nothing is queued. */
        [[nodiscard]] Script::TScriptResult<void> Queue ( FEntry &InEntry ) noexcept;

        void RequestDetach ( FEntry &InEntry ) noexcept;

        /**
         * @brief Loads the mods of InNames that are not running, dependencies first.
         * @return What could not be loaded; those entries are `Failed`.
         */
        [[nodiscard]] TVector<FModFailure> LoadSet ( const TVector<FString> &InNames ) noexcept;

        /** @brief Detaches what runs of InNames (dependents first), then LoadSet. */
        [[nodiscard]] TVector<FModFailure> ReloadSet ( const TVector<FString> &InNames ) noexcept;

        /** @brief Logs and publishes failures nobody asked a question about. */
        void Report ( const TVector<FModFailure> &InFailures ) noexcept;

        /** @brief Calls `OnUpdate( dt )` in every running mod; a failing one is reported once and silenced. */
        void UpdateMods ( Float64 InDeltaSeconds ) noexcept;

        void LoadAll () noexcept;
        void PollChanges () noexcept;
        void MarkFailed ( FEntry &InEntry, Script::FScriptError InError, Bool bInPublish ) noexcept;
        void PublishAttached () noexcept;

    private:

        Runtime::FEngineBus &Bus;
        Filesystem::IFileSystem &FileSystem;
        FScriptLanguageCatalog &Languages;
        const FModManagerSettings Settings;

        TVector<FEntry> Entries;
        TVector<FModDiscoveryIssue> Issues;
        Filesystem::FFileWatcher Watcher;
        TVector<FString> PendingReload; /**< Seen changed: reloaded at the first scan that finds nothing new. */
        FString AttachedName;
        Float64 PollElapsed = 0.0;
        Bool bLoadPending   = false;
    };

} // namespace Scripting

} // namespace Lumen
