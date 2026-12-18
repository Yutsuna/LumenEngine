/**
 * @file ConsoleStub.hpp
 * @brief Stands for the console provider in tests of modules that register console state.
 */

#pragma once

#include <Engine/EngineModule.hpp>
#include <Errors/RuntimeError.hpp>

#include <Services/ConsoleService.hpp>
#include <Services/ServiceOwner.hpp>

#include <String/String.hpp>
#include <Templates/Vector.hpp>

#include <algorithm>

namespace Lumen
{

namespace Tests
{

    /** @brief Stands for the console provider: keeps what modules register and drops it on release. */
    class FConsoleStub final : public Runtime::FEngineModule
    {
    public:

        struct FVariable final
        {
            FString Owner;
            FString Name;
            FConsoleVariableRegistration Registration;
        };

        struct FCommand final
        {
            FString Owner;
            FString Name;
            FConsoleCommandRegistration Registration;
        };

        explicit FConsoleStub ( Runtime::FEngineBus &InBus ) noexcept : FEngineModule( InBus, "Console" )
        {
            /* */
        }

        TVector<FVariable> Variables;
        TVector<FCommand> Commands;
        UInt32 ReleaseCount = 0U;
        Bool bRefuse        = false;

    protected:

        [[nodiscard]] Runtime::TRuntimeResult<void> OnStartImpl () noexcept override
        {
            Respond( Topics::Console::RegisterVariable, this, &FConsoleStub::OnRegisterVariable );
            Respond( Topics::Console::RegisterCommand, this, &FConsoleStub::OnRegisterCommand );
            Subscribe( Topics::Console::UnregisterOwner, this, &FConsoleStub::OnUnregister );
            return {};
        }

    private:

        [[nodiscard]] Runtime::TRuntimeResult<void> OnRegisterVariable ( const Runtime::FBusRequestContext &InContext,
                                                                         const FConsoleVariableRegistration &InRequest ) noexcept
        {
            if ( bRefuse )
            {
                return Runtime::RuntimeFailure( Runtime::ERuntimeStage::Init, Runtime::ERuntimeErrorCode::WiringError, "Taken." );
            }
            Variables.push_back(
                { .Owner = FString( InContext.Caller ), .Name = FString( InRequest.Name ), .Registration = InRequest } );
            return {};
        }

        [[nodiscard]] Runtime::TRuntimeResult<void> OnRegisterCommand ( const Runtime::FBusRequestContext &InContext,
                                                                        const FConsoleCommandRegistration &InRequest ) noexcept
        {
            Commands.push_back(
                { .Owner = FString( InContext.Caller ), .Name = FString( InRequest.Name ), .Registration = InRequest } );
            return {};
        }

        void OnUnregister ( const FServiceOwnerRelease &InOwner ) noexcept
        {
            ++ReleaseCount;
            std::erase_if( Variables, [&InOwner] ( const FVariable &InEntry )
            {
                return InEntry.Owner == InOwner.Owner;
            } );
            std::erase_if( Commands, [&InOwner] ( const FCommand &InEntry )
            {
                return InEntry.Owner == InOwner.Owner;
            } );
        }
    };

} // namespace Tests

} // namespace Lumen
