/**
 * @file EngineRuntime.hpp
 * @brief Runtime composition root and owner of the engine frame loop.
 */

#pragma once

#include "Services/MulticastDelegate.hpp"
#include <Core/NonCopyable.hpp>
#include <Core/NonMovable.hpp>

#include <Memory/UniquePtr.hpp>
#include <Templates/Vector.hpp>

#include <RuntimeExport.hpp>

#include <Engine/EngineBus.hpp>
#include <Engine/EngineConfig.hpp>
#include <Errors/RuntimeError.hpp>
#include <Services/EngineModuleService.hpp>
#include <Services/ShaderService.hpp>

namespace Lumen
{

namespace Runtime
{

    class FEngineModule;
    class FEngineShaderModule;

    /**
     * @struct FEngineRunSummary
     * @brief Observable result of one completed Runtime loop.
     */
    struct FEngineRunSummary final
    {
        UInt64 FrameCount      = 0ULL;
        Float64 ElapsedSeconds = 0.0;
        Bool bInterrupted      = false;
    };

    /**
     * @struct FRuntimeLoopCounters
     * @brief What the running loop adds up. Durations are real: MaxFrameTime never caps them.
     */
    struct FRuntimeLoopCounters final
    {
        UInt64 TickCount         = 0ULL; /**< Completed ticks. */
        Float64 ElapsedSeconds   = 0.0;  /**< Time those ticks took, frame limiter included. */
        Float64 BusySeconds      = 0.0;  /**< Time those ticks took, frame limiter excluded. */
        Float64 WorstTickSeconds = 0.0;  /**< Longest tick since the reader last put this back to 0. */
        USize ModuleCount        = 0ULL; /**< Modules running in the current tick. */
    };

    /**
     * @class FEngineRuntime
     * @brief Owns service providers and publishes the ordered frame phases on the game thread.
     */
    class RUNTIME_EXPORT FEngineRuntime final : public FNonCopyable, public FNonMovable
    {
    public:

        explicit FEngineRuntime ( FEngineConfig InConfig ) noexcept;
        ~FEngineRuntime () noexcept;

    public:

        /** @brief Adds a client module, started after the engine providers and the linked plugins. */
        [[nodiscard]] TRuntimeResult<void> AddModule ( TUniquePtr<FEngineModule> InModule ) noexcept;

        /**
         * @brief Queues a module to be started while running (also Topics::Engine::AttachModule).
         * @details It starts at the next frame boundary, before Frame.Input, after every provider.
         *          A failed start or unmet required wiring destroys it and is reported on
         *          Topics::Engine::ModuleAttachFailed.
         * @return InvalidState when stopped, null, or the name is already taken.
         */
        [[nodiscard]] TRuntimeResult<void> AttachModule ( TUniquePtr<FEngineModule> InModule ) noexcept;

        /**
         * @brief Queues the stop and destruction of an attached module (also Topics::Engine::DetachModule).
         * @details Only modules that came through AttachModule can leave: providers and modules
         *          added by AddModule are refused at the frame boundary with a warning.
         */
        void DetachModule ( FStringView InName ) noexcept;

        /**
         * @brief Registers one shader manifest with the Shader provider.
         * @details May be called before or after Start; manifests accumulated through the
         *          bootstrap registry are drained by Start through this same entry point.
         */
        [[nodiscard]] TRuntimeResult<void> RegisterShaderManifest ( FShaderManifest InManifest ) noexcept;

        /** @brief Starts the runtime. */
        [[nodiscard]] TRuntimeResult<void> Start () noexcept;

        /** @brief Runs the runtime. */
        [[nodiscard]] TRuntimeResult<FEngineRunSummary> Run () noexcept;

        /** @brief Stops the runtime. */
        void Stop () noexcept;

        /** @brief Requests the runtime to exit. */
        void RequestExit () noexcept;

        [[nodiscard]] FEngineBus &GetBus () noexcept;

    private:

        /**
         * @struct FModuleChange
         * @brief One queued operation: attach Module, or detach Name when Module is null.
         */
        struct FModuleChange final
        {
            FString Name;
            TUniquePtr<FEngineModule> Module;
        };

    private:

        void PopulateModules ();

        /**
         * @brief Inserts the registered plugins, then the Runtime's own settings and statistics services,
         *        between the engine providers and the client modules.
         */
        [[nodiscard]] TRuntimeResult<void> ComposePlugins () noexcept;

        TRuntimeResult<void> StartModules () noexcept;
        void StopModules () noexcept;
        void OnExitRequested ( const FBusExitRequested &InEvent ) noexcept;

        [[nodiscard]] TRuntimeResult<void> OnAttachModuleRequested ( const FEngineModuleFactory &InFactory ) noexcept;
        void OnDetachModuleRequested ( const FEngineModuleRef &InModule ) noexcept;

        /** @brief True when InName is running or will be once the queue is applied. */
        [[nodiscard]] Bool IsModuleNameTaken ( FStringView InName ) const noexcept;

        /** @brief Frame boundary: applies the operations queued so far, in request order. */
        void ApplyModuleChanges () noexcept;
        void StartAttachedModule ( TUniquePtr<FEngineModule> InModule ) noexcept;
        void StopAttachedModule ( FStringView InName ) noexcept;

    private:

        FEngineConfig Config;
        FRuntimeLoopCounters LoopCounters;
        FEngineBus Bus;
        TVector<TUniquePtr<FEngineModule>> Modules;
        TVector<TUniquePtr<FEngineModule>> AttachedModules; /**< Started after Modules, stopped before. */
        TVector<FModuleChange> PendingModuleChanges;
        FEngineShaderModule *ShaderProvider = nullptr;
        USize ProviderCount                 = 0ULL; /**< Leading entries of Modules owned by the engine itself. */
        FSubscription ExitSubscription;
        FSubscription AttachSubscription;
        FSubscription DetachSubscription;
        Bool bStarted       = false;
        Bool bStopped       = false;
        Bool bExitRequested = false;
        Bool bInterrupted   = false;
    };

    /**
     * @brief Runs the engine with the given configuration.
     *
     * @param InConfig The configuration to run the engine with.
     * @return A result containing the run summary or an error.
     */
    [[nodiscard]] RUNTIME_EXPORT TRuntimeResult<FEngineRunSummary> Run ( FEngineConfig InConfig ) noexcept;

    /**
     * @brief Runs the engine after a client appended its modules to the composition root.
     *
     * @param InConfig The configuration to run the engine with.
     * @param InConfigure A delegate callback to configure the engine runtime.
     * @return A result containing the run summary or an error.
     */
    [[nodiscard]] RUNTIME_EXPORT TRuntimeResult<FEngineRunSummary>
    Run ( FEngineConfig InConfig, const TDelegateCallback<FEngineRuntime &> &InConfigure ) noexcept;

} // namespace Runtime

} // namespace Lumen
