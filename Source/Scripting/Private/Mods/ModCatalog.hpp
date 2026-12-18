/**
 * @file ModCatalog.hpp
 * @brief The installed mods, where each one stands, and how they depend on each other.
 */

#pragma once

#include <Core/CoreTypes.hpp>
#include <Core/NonCopyable.hpp>

#include <Filesystem/IFileSystem.hpp>
#include <Filesystem/Path.hpp>

#include <Memory/SharedPtr.hpp>
#include <Memory/Span.hpp>

#include <Mods/ModDiscovery.hpp>
#include <Mods/ModInstance.hpp>
#include <Mods/ModLoadOrder.hpp>

#include <Script/ScriptError.hpp>

#include <Scripting/ModDescriptor.hpp>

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
     * @struct FModEntry
     * @brief One known mod.
     */
    struct FModEntry final
    {
        FModDescriptor Descriptor;
        Filesystem::FPath Directory;
        EModState State = EModState::Unloaded;
        FString Problem; /**< Why it is not running, or what broke while it runs; empty otherwise. */
        TSharedPtr<FModInstance> Instance;
        TQueue<TSharedPtr<FModInstance>> PendingAttaches; /**< Queued attaches waiting for their engine event, in order. */
        TVector<FString> SessionGrants;                   /**< Patterns granted from the console, kept across reloads. */

        /** @brief Whether it is loaded, or about to be. */
        [[nodiscard]] Bool IsRunning () const noexcept;

        /** @brief The environment of the running mod; `Unavailable` until it has started and once it has stopped. */
        [[nodiscard]] Script::TScriptResult<IScriptContext *> RequireContext () const noexcept;
    };

    /**
     * @class FModCatalog
     * @brief Finds mods on disk and by name, and answers who depends on whom. Names compare in any case.
     * @details It starts and stops nothing. Pointers to entries last until the next Discover.
     */
    class FModCatalog final : public FNonCopyable
    {
    public:

        /** @param InRoots The directories holding one directory per mod, searched in order. */
        FModCatalog ( Filesystem::IFileSystem &InFileSystem, TVector<FString> InRoots ) noexcept;

    public:

        /** @brief Rescans the roots: new mods are known, a mod that is not running takes its descriptor again. */
        void Discover () noexcept;

        /** @brief Reads the descriptor of InOutMod again from its directory; the entry is untouched on failure. */
        [[nodiscard]] Script::TScriptResult<void> Refresh ( FModEntry &InOutMod ) const noexcept;

        void Clear () noexcept;

    public:

        [[nodiscard]] TSpan<FModEntry> GetMods () noexcept;
        [[nodiscard]] TSpan<const FModEntry> GetMods () const noexcept;

        /** @brief The directories whose `mod.toml` could not be used, with the reason. */
        [[nodiscard]] TSpan<const FModDiscoveryIssue> GetIssues () const noexcept;

        /** @return Null for an unknown name. */
        [[nodiscard]] FModEntry *Find ( FStringView InName ) noexcept;
        [[nodiscard]] const FModEntry *Find ( FStringView InName ) const noexcept;

        /** @brief The mod an engine module runs (`Mod.<Name>`); null for any other module. */
        [[nodiscard]] FModEntry *FindByModule ( FStringView InModuleName ) noexcept;

        /** @brief Find for a name someone typed: an unknown one is refused with the way to list them. */
        [[nodiscard]] Script::TScriptResult<FModEntry *> Require ( FStringView InName ) noexcept;

    public:

        /** @brief The load order of every known mod; its indices are those of GetMods. */
        [[nodiscard]] FModOrder ComputeOrder () const noexcept;

        /** @brief InNames and every mod depending on one of them, directly or not: dependencies first, unloadable last. */
        [[nodiscard]] TVector<FString> CollectDependents ( TSpan<const FString> InNames ) const noexcept;

    private:

        Filesystem::IFileSystem &FileSystem;
        const TVector<FString> Roots;
        TVector<FModEntry> Mods;
        TVector<FModDiscoveryIssue> Issues;
    };

    /** @brief Whether InNames holds InName, in any case. */
    [[nodiscard]] Bool ContainsModName ( TSpan<const FString> InNames, FStringView InName ) noexcept;

} // namespace Scripting

} // namespace Lumen
