/**
 * @file EngineModuleService.hpp
 * @brief Bus contract for attaching and detaching engine modules while the Runtime is running.
 */

#pragma once

#include <Engine/EngineBus.hpp>
#include <Errors/RuntimeError.hpp>

#include <Memory/UniquePtr.hpp>
#include <String/String.hpp>
#include <Templates/Function.hpp>

namespace Lumen
{

namespace Runtime
{
    class FEngineModule;
} // namespace Runtime

/**
 * @struct FEngineModuleFactory
 * @brief Engine.AttachModule payload: a factory, because a module cannot be moved out of a const request.
 */
struct FEngineModuleFactory final
{
    FString Name; /**< Must be the name of the module Create returns. */
    TFunction<TUniquePtr<Runtime::FEngineModule>( Runtime::FEngineBus &InBus )> Create;
};

/**
 * @struct FEngineModuleRef
 * @brief Designates one module by name (detach command, attach and detach events).
 */
struct FEngineModuleRef final
{
    FString Name;
};

/**
 * @struct FEngineModuleFailure
 * @brief Why a queued module could not be attached; nothing of it remains on the bus.
 */
struct FEngineModuleFailure final
{
    FString Name;
    Runtime::FRuntimeError Error;
};

namespace Topics
{
    namespace Engine
    {
        /** @brief Success means queued: the module starts at the next frame boundary. */
        inline constexpr Runtime::TBusRequestTopic<FEngineModuleFactory, Runtime::TRuntimeResult<void>> AttachModule{
            .Name = "Engine.AttachModule" };
        inline constexpr Runtime::TBusCommandTopic<FEngineModuleRef> DetachModule{ .Name = "Engine.DetachModule" };
        inline constexpr Runtime::TBusEventTopic<FEngineModuleRef> ModuleAttached{ .Name = "Engine.ModuleAttached" };
        inline constexpr Runtime::TBusEventTopic<FEngineModuleRef> ModuleDetached{ .Name = "Engine.ModuleDetached" };
        inline constexpr Runtime::TBusEventTopic<FEngineModuleFailure> ModuleAttachFailed{ .Name = "Engine.ModuleAttachFailed" };
    } // namespace Engine
} // namespace Topics

} // namespace Lumen
