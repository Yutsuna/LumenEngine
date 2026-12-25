/**
 * @file EngineShaderModule.hpp
 * @brief Shader provider owning the engine-wide program loader and manifest registry.
 */

#pragma once

#include <Engine/EngineModule.hpp>
#include <Errors/RuntimeError.hpp>
#include <Services/ShaderService.hpp>

#include <Filesystem/IFileSystem.hpp>

#include <Memory/SharedPtr.hpp>
#include <Memory/UniquePtr.hpp>
#include <Templates/Map.hpp>
#include <Templates/Optional.hpp>

#include <ShaderCompiler/ShaderProgramLoader.hpp>

namespace Lumen
{

class FShaderProgramLoader;

namespace Runtime
{

    /**
     * @brief Resolves the name of a shader program as the module InCaller writes it.
     * @return InLogicalName when it already names its owner (`Owner/Name`), else that name in the scope of the caller;
     *         empty when there is no caller to scope it.
     */
    [[nodiscard]] TOptional<FString> ResolveShaderProgramName ( FStringView InCaller, FStringView InLogicalName ) noexcept;

    /**
     * @class FEngineShaderModule
     * @brief Owns the unique FShaderProgramLoader and answers `Shader.Load` requests.
     * @details Manifests register scoped entries (`Owner/Name`) before or after Start;
     *          loading resolves the caller's logical name inside its own module scope,
     *          so two modules may own a program of the same name. The loader is built at
     *          Start from the configured search roots (default: the executable resource
     *          directory, never the working directory). The provider knows no individual
     *          shader file: programs and their includes resolve generically through the
     *          loader's search roots and environment, and missing files surface at Load.
     */
    class FEngineShaderModule final : public FEngineModule
    {
    public:

        /**
         * @struct FConfig
         * @brief Replaceable provider services; empty fields select executable defaults at Start.
         */
        struct FConfig final
        {
            TSharedPtr<Filesystem::IFileSystem> FileSystem;
            TVector<FString> SearchRoots;
        };

        explicit FEngineShaderModule ( FEngineBus &InBus, FConfig InConfig = {} ) noexcept;
        ~FEngineShaderModule () noexcept override;

    public:

        /** @brief Validates and registers one manifest transactionally; duplicates are rejected whole. */
        [[nodiscard]] TRuntimeResult<void> AddManifest ( FShaderManifest InManifest ) noexcept;

        /**
         * @brief Validates a whole batch against the registry and itself, then registers it all.
         * @details The bootstrap drain uses this so a rejected batch registers nothing and
         *          leaves the pending registry intact for a corrected retry.
         */
        [[nodiscard]] TRuntimeResult<void> AddManifests ( const TVector<FShaderManifest> &InManifests ) noexcept;

        /**
         * @brief Returns the compiled raster shader set (compiled once, then cached).
         * @details Compiled from a directory scan of the packaged raster programs, like the path tracing set.
         * @return The shared immutable set, or the loader failure naming its cause.
         */
        [[nodiscard]] FRasterShaderSetResult GetRasterShaderSet () noexcept;

        /**
         * @brief Returns the compiled path tracing shader set (compiled once, then cached).
         * @details The set is produced by the loader from a directory scan of the packaged
         *          program stages: no stage file name is known here. A renderer provider
         *          opening a path tracing session consumes it verbatim.
         * @return The shared immutable set, or the loader failure naming its cause.
         */
        [[nodiscard]] FPathTracingShaderSetResult GetPathTracingShaderSet () noexcept;

    protected:

        [[nodiscard]] TRuntimeResult<void> OnStartImpl () noexcept override;
        void OnStopImpl () noexcept override;

    private:

        /**
         * @brief Validates one manifest against the registered entries plus InOutPendingKeys.
         * @details Appends the manifest's scoped keys to InOutPendingKeys as they validate, so a
         *          batch shares one duplicate domain; inserts nothing itself.
         */
        [[nodiscard]] TRuntimeResult<void> ValidateManifest ( const FShaderManifest &InManifest,
                                                              TVector<FString> &InOutPendingKeys ) const noexcept;

        [[nodiscard]] FLoadShaderResult OnLoad ( const FBusRequestContext &InContext, const FString &InLogicalName ) noexcept;

    private:

        FConfig Config;
        TUniquePtr<FShaderProgramLoader> Loader;
        TMap<FString, FShaderManifestEntry> Entries;
    };

} // namespace Runtime

} // namespace Lumen
