/**
 * @file ScriptingTestModules.hpp
 * @brief Modules and plugin registry scope shared by the scripting tests.
 */

#pragma once

#include <Engine/EngineBus.hpp>
#include <Engine/EngineModule.hpp>
#include <Engine/EnginePlugin.hpp>

#include <Scripting/ScriptLanguageRegistrar.hpp>
#include <Scripting/ScriptingService.hpp>

#include "FakeLanguage.hpp"

namespace Lumen
{

namespace Tests
{

    /**
     * @brief An engine composes the linked plugins but 'Scripting', which the tests add themselves on the disk they choose.
     * @details The registry is process-wide: what it held comes back with the scope.
     */
    class FPluginScope final : public FNonCopyable
    {
    public:

        explicit FPluginScope ( const Bool bInKeepOthers )
        {
            Linked.assign( Runtime::GetEnginePlugins().begin(), Runtime::GetEnginePlugins().end() );
            Runtime::ClearEnginePlugins();
            for ( const Runtime::FEnginePluginDesc &Plugin : Linked )
            {
                if ( bInKeepOthers and Plugin.Name != "Scripting" )
                {
                    Runtime::RegisterEnginePlugin( Plugin );
                }
            }
        }

        ~FPluginScope () noexcept
        {
            Runtime::ClearEnginePlugins();
            for ( const Runtime::FEnginePluginDesc &Plugin : Linked )
            {
                Runtime::RegisterEnginePlugin( Plugin );
            }
        }

    private:

        TVector<Runtime::FEnginePluginDesc> Linked;
    };

    /** @brief Plays a language plugin: registers one language when it starts. */
    class FLanguageHost final : public Runtime::FEngineModule
    {
    public:

        FLanguageHost ( Runtime::FEngineBus &InBus, const FStringView InName, Tests::FFakeLanguage &InLanguage ) noexcept
            : FEngineModule( InBus, InName ), Language( InLanguage )
        {
            /* */
        }

        Runtime::TRuntimeResult<void> Registration{};

    protected:

        [[nodiscard]] Runtime::TRuntimeResult<void> OnStartImpl () noexcept override
        {
            Scripting::FScriptLanguageRegistrar Registrar{ GetProviderScope() };
            Registration = Registrar.Register( Language );
            return {};
        }

    private:

        Tests::FFakeLanguage &Language;
    };

} // namespace Tests

} // namespace Lumen
