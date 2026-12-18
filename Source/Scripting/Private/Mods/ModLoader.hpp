/**
 * @file ModLoader.hpp
 * @brief Attaching mods to the engine and detaching them.
 */

#pragma once

#include <Core/CoreTypes.hpp>
#include <Core/NonCopyable.hpp>

#include <Engine/EngineBus.hpp>

#include <Memory/Span.hpp>

#include <Mods/ModCatalog.hpp>

#include <ScriptContextFactory.hpp>

#include <Script/ScriptError.hpp>

#include <Scripting/ModService.hpp>

#include <Services/EngineModuleService.hpp>

#include <String/String.hpp>

#include <Templates/Vector.hpp>

namespace Lumen
{

namespace Scripting
{

    /**
     * @class FModLoader
     * @brief Turns mods of the catalog into engine modules and keeps their state in step with the engine.
     * @details A mod runs as a module attached live (`Engine.AttachModule`): loading and unloading are requests applied at
     *          a frame boundary, and what came of them arrives on the `Engine.Module*` events, which the owner subscribes
     *          to the On... methods. Game thread only.
     */
    class FModLoader final : public FNonCopyable
    {
    public:

        /** @brief Every reference must outlive the loader. */
        FModLoader ( Runtime::FEngineBus &InBus, FModCatalog &InCatalog, const FScriptContextFactory &InContexts ) noexcept;

    public:

        /**
         * @brief Starts the mods of InNames that are not running, dependencies first, from their files as they are now.
         * @return What could not be loaded; those mods are `Failed`, the others start at the next frame.
         */
        [[nodiscard]] TVector<FModFailure> Load ( TSpan<const FString> InNames ) noexcept;

        /** @brief Detaches the mods of InNames, which come dependencies first: dependents leave before what they need. */
        void Unload ( TSpan<const FString> InNames ) noexcept;

        /** @brief Logs and publishes a failure nobody is waiting for. */
        void Report ( const FModFailure &InFailure ) noexcept;

    public:

        void OnModuleAttached ( const FEngineModuleRef &InModule ) noexcept;
        void OnModuleDetached ( const FEngineModuleRef &InModule ) noexcept;
        void OnModuleAttachFailed ( const FEngineModuleFailure &InFailure ) noexcept;

    private:

        /** @brief Creates the instance of InOutMod and asks the engine to attach its module. */
        [[nodiscard]] Script::TScriptResult<void> Attach ( FModEntry &InOutMod ) noexcept;

        void Detach ( FModEntry &InOutMod ) noexcept;

        /**
         * @brief Takes the oldest attach of a module the engine has just answered for.
         * @return Its mod, when that attach is the one it waits for; null when it was superseded, or is no mod.
         */
        [[nodiscard]] FModEntry *TakeAnswered ( FStringView InModuleName ) noexcept;

        Runtime::FEngineBus &Bus;
        FModCatalog &Catalog;
        const FScriptContextFactory &Contexts;
    };

} // namespace Scripting

} // namespace Lumen
