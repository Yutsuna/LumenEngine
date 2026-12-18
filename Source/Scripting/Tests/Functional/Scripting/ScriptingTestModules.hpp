/**
 * @file ScriptingTestModules.hpp
 * @brief Modules the scripting tests play: a language plugin and a console provider.
 */

#pragma once

#include <Console/ConsoleRegistrar.hpp>

#include <Engine/EngineBus.hpp>
#include <Engine/EngineModule.hpp>

#include <Parser/ParserPath.hpp>

#include <Scripting/ScriptLanguageRegistrar.hpp>
#include <Scripting/ScriptingService.hpp>

#include "FakeLanguage.hpp"

namespace Lumen
{

namespace Tests
{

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

    /** @brief Plays the console: keeps the commands registered with it and runs them as a line would. */
    class FConsoleStub final : public Runtime::FEngineModule
    {
    public:

        explicit FConsoleStub ( Runtime::FEngineBus &InBus ) noexcept : FEngineModule( InBus, "ConsoleStub" )
        {
            /* */
        }

        [[nodiscard]] Script::TScriptResult<FString> Run ( const FStringView InCommand, const TVector<FString> &InArguments = {} )
        {
            for ( const FEntry &Entry : Commands )
            {
                if ( Entry.Name == InCommand )
                {
                    auto Reply = Entry.Registration.Execute( Entry.Registration.Context, InArguments );
                    if ( not Reply )
                    {
                        return MakeUnexpected( std::move( Reply.Error() ) );
                    }
                    return Reply->Kind == Parser::EValueKind::String ? Reply->Text : FString{};
                }
            }
            return MakeUnexpected(
                Script::FScriptError{ .Code = Script::EScriptErrorCode::UnknownName, .Message = "no such command" } );
        }

        [[nodiscard]] Bool Has ( const FStringView InCommand ) const noexcept
        {
            for ( const FEntry &Entry : Commands )
            {
                if ( Entry.Name == InCommand )
                {
                    return true;
                }
            }
            return false;
        }

        UInt32 Releases = 0U;

    protected:

        [[nodiscard]] Runtime::TRuntimeResult<void> OnStartImpl () noexcept override
        {
            Respond( Topics::Console::RegisterCommand, this, &FConsoleStub::OnRegisterCommand );
            Advertise( Topics::Console::UnregisterOwner );
            Subscribe( Topics::Console::UnregisterOwner, this, &FConsoleStub::OnRelease );
            return {};
        }

    private:

        struct FEntry final
        {
            FString Name;
            FConsoleCommandRegistration Registration;
        };

        [[nodiscard]] Runtime::TRuntimeResult<void>
        OnRegisterCommand ( const Runtime::FBusRequestContext &, const FConsoleCommandRegistration &InRegistration ) noexcept
        {
            Commands.push_back( FEntry{ .Name = FString( InRegistration.Name ), .Registration = InRegistration } );
            return {};
        }

        void OnRelease ( const FServiceOwnerRelease & ) noexcept
        {
            ++Releases;
            Commands.clear();
        }

        TVector<FEntry> Commands;
    };

} // namespace Tests

} // namespace Lumen
