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
     * @class FEngineRuntime
     * @brief Owns service providers and publishes the ordered frame phases on the game thread.
     */
    class RUNTIME_EXPORT FEngineRuntime final : public FNonCopyable, public FNonMovable
    {
    public:

        explicit FEngineRuntime ( FEngineConfig InConfig ) noexcept;
        ~FEngineRuntime () noexcept;

    public:

        /** @brief Adds a module to the runtime. */
        [[nodiscard]] TRuntimeResult<void> AddModule ( TUniquePtr<FEngineModule> InModule ) noexcept;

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

        void PopulateModules ();
        TRuntimeResult<void> StartModules () noexcept;
        void StopModules () noexcept;
        void OnExitRequested ( const FBusExitRequested &InEvent ) noexcept;

    private:

        FEngineConfig Config;
        FEngineBus Bus;
        TVector<TUniquePtr<FEngineModule>> Modules;
        FEngineShaderModule *ShaderProvider = nullptr;
        FSubscription ExitSubscription;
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
