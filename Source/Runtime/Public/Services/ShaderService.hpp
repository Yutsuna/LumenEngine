/**
 * @file ShaderService.hpp
 * @brief Shader program manifest and scoped loading service contract.
 */

#pragma once

#include <Engine/EngineBus.hpp>
#include <RuntimeExport.hpp>

#include <Renderer/Frame/RenderFrameContracts.hpp>

#include <ShaderCompiler/ShaderCompilerTypes.hpp>

#include <Memory/SharedPtr.hpp>

#include <String/String.hpp>

#include <Templates/Expected.hpp>
#include <Templates/Vector.hpp>

namespace Lumen
{

/**
 * @struct FShaderManifestEntry
 * @brief One named shader program declared by a module manifest.
 * @details File names are relative to the shader provider's search roots (the executable
 *          resource directory by default) and carry the owning module's directory, so two
 *          modules can own a program of the same logical name without colliding on disk.
 */
struct RUNTIME_EXPORT FShaderManifestEntry final
{
    FString Name;
    FString VertexFile;
    FString PixelFile;
};

/**
 * @struct FShaderManifest
 * @brief The shader programs one module contributes to the Shader service.
 * @details Registration scopes every entry as `<OwnerModule>/<Name>`; callers then ask for
 *          the logical name and the provider prepends the calling module's own scope.
 */
struct RUNTIME_EXPORT FShaderManifest final
{
    FString OwnerModule;
    TVector<FShaderManifestEntry> Entries;
};

/** @brief Result of one `Shader.Load` request: the immutable set shared with the loader registry. */
using FLoadShaderResult = TExpected<TSharedPtr<const FRenderShaderSet>, FShaderCompileError>;

/**
 * @brief Appends one manifest to the process-wide bootstrap registry.
 * @details Called by generated manifest translation units at static-initialization time,
 *          before any Runtime instance exists; FEngineRuntime drains the registry at Start.
 *          Validation and duplicate rejection happen at drain time, not here. The registry
 *          is single-drain process state: exactly one Runtime drains it (at its Start), so
 *          the engine runs one Runtime per process, and registration is confined to static
 *          initialization or the pre-Start game thread — it is not synchronized.
 */
RUNTIME_EXPORT void RegisterShaderManifest ( FShaderManifest InManifest ) noexcept;

/** @brief Returns the bootstrap registry accumulated so far. */
[[nodiscard]] RUNTIME_EXPORT const TVector<FShaderManifest> &GetShaderManifests () noexcept;

/** @brief Clears the bootstrap registry; called by Runtime Start after a successful drain. */
RUNTIME_EXPORT void ClearShaderManifests () noexcept;

/**
 * @struct FShaderManifestRegistrar
 * @brief Static-initialization registrar emitted into generated manifest translation units.
 */
struct RUNTIME_EXPORT FShaderManifestRegistrar final
{
    explicit FShaderManifestRegistrar ( FShaderManifest InManifest ) noexcept;
};

namespace Topics
{

    namespace Shader
    {

        /**
         * @brief Request topic loading one forward-pass shader program by logical name.
         * @details The name is resolved in the calling module's own scope first (see
         *          FShaderManifest); a name already containing `/` is taken as fully
         *          qualified. The reply carries the compiler's located errors unchanged.
         */
        inline constexpr Runtime::TBusRequestTopic<FString, FLoadShaderResult> Load{
            .Name = "Shader.Load",
        };

    } // namespace Shader

} // namespace Topics

} // namespace Lumen
