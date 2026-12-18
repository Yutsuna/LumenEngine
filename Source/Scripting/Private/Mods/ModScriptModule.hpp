/**
 * @file ModScriptModule.hpp
 * @brief The engine module a loaded mod runs as.
 */

#pragma once

#include <Core/CoreTypes.hpp>

#include <Engine/EngineBus.hpp>
#include <Engine/EngineModule.hpp>

#include <Errors/RuntimeError.hpp>

#include <Memory/SharedPtr.hpp>

#include <Mods/ModInstance.hpp>

#include <Script/ScriptError.hpp>

#include <String/StringView.hpp>

namespace Lumen
{

namespace Scripting
{

    /**
     * @class FModScriptModule
     * @brief Runs one mod: starts its context, runs its entry script and its hooks, and gives everything back on stop.
     * @details Attached with `Engine.AttachModule` under the name `Mod.<Name>`, so whatever the mod subscribes to or
     *          registers on the bus is released by the engine module machinery when it is detached, and a mod that fails
     *          to start leaves nothing behind. A start error is the module's: the game goes on without it.
     */
    class FModScriptModule final : public Runtime::FEngineModule
    {
    public:

        FModScriptModule ( Runtime::FEngineBus &InBus, FStringView InModuleName, TSharedRef<FModInstance> InInstance ) noexcept;

    protected:

        [[nodiscard]] Runtime::TRuntimeResult<void> OnStartImpl () noexcept override;
        void OnStopImpl () noexcept override;

    private:

        /** @brief Runs the first script of the mod found for one of the language's extensions. */
        [[nodiscard]] Script::TScriptResult<void> RunEntry () noexcept;

        /** @brief Creates the context, runs the entry script, then its `OnLoad`. */
        [[nodiscard]] Script::TScriptResult<void> Start () noexcept;

        /** @brief Gives back what the script registered by name, then frees what it holds. */
        void DropContext () noexcept;

        TSharedRef<FModInstance> Instance;
    };

} // namespace Scripting

} // namespace Lumen
