/**
 * @file ScriptingTestModules.hpp
 * @brief Modules the scripting tests play: a language plugin and a console provider.
 */

#pragma once

#include <Console/ConsoleRegistrar.hpp>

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
            auto Reply = RunValue( InCommand, InArguments );
            if ( not Reply )
            {
                return MakeUnexpected( std::move( Reply.Error() ) );
            }
            return Reply->Kind == Parser::EValueKind::String ? Reply->Text : FString{};
        }

        /** @brief Runs a command and keeps what it answered as a value (a script result is not always text). */
        [[nodiscard]] Script::TScriptResult<Script::FValue> RunValue ( const FStringView InCommand,
                                                                       const TVector<FString> &InArguments = {} )
        {
            const FEntry *const Entry = Find( InCommand );
            if ( Entry == nullptr )
            {
                return MakeUnexpected(
                    Script::FScriptError{ .Code = Script::EScriptErrorCode::UnknownName, .Message = "no such command" } );
            }
            return Entry->Registration.Execute( Entry->Registration.Context, InArguments );
        }

        /** @brief What a raw-line command shows as its prompt; empty when it has no input mode. */
        [[nodiscard]] FString PromptOf ( const FStringView InCommand ) const
        {
            const FEntry *const Entry = Find( InCommand );
            return Entry != nullptr and Entry->Registration.GetPrompt != nullptr
                       ? Entry->Registration.GetPrompt( Entry->Registration.Context )
                       : FString{};
        }

        /** @brief What a raw-line command completes for InText. */
        [[nodiscard]] TVector<FString> CompleteOf ( const FStringView InCommand, const FStringView InText ) const
        {
            TVector<FString> Completions;
            const FEntry *const Entry = Find( InCommand );
            if ( Entry != nullptr and Entry->Registration.Complete != nullptr )
            {
                Entry->Registration.Complete( Entry->Registration.Context, InText, Completions );
            }
            return Completions;
        }

        [[nodiscard]] Bool Has ( const FStringView InCommand ) const noexcept
        {
            return Find( InCommand ) != nullptr;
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
            FString Owner;
            FConsoleCommandRegistration Registration;
        };

        [[nodiscard]] const FEntry *Find ( const FStringView InCommand ) const noexcept
        {
            for ( const FEntry &Entry : Commands )
            {
                if ( Entry.Name == InCommand )
                {
                    return &Entry;
                }
            }
            return nullptr;
        }

        [[nodiscard]] Runtime::TRuntimeResult<void>
        OnRegisterCommand ( const Runtime::FBusRequestContext &InContext,
                            const FConsoleCommandRegistration &InRegistration ) noexcept
        {
            Commands.push_back( FEntry{
                .Name = FString( InRegistration.Name ), .Owner = FString( InContext.Caller ), .Registration = InRegistration } );
            return {};
        }

        void OnRelease ( const FServiceOwnerRelease &InRelease ) noexcept
        {
            ++Releases;
            std::erase_if( Commands, [&InRelease] ( const FEntry &InEntry ) noexcept
            {
                return InEntry.Owner == InRelease.Owner;
            } );
        }

        TVector<FEntry> Commands;
    };

} // namespace Tests

} // namespace Lumen
