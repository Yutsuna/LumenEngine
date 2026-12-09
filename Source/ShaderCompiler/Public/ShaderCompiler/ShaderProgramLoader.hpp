/**
 * @file ShaderProgramLoader.hpp
 * @brief Stateful loader turning declarative shader programs into renderer shader sets.
 */

#pragma once

#include <Renderer/Frame/RenderFrameContracts.hpp>

#include <ShaderCompiler/ShaderCompiler.hpp>
#include <ShaderCompiler/ShaderProgramLibrary.hpp>
#include <ShaderCompilerExport.hpp>

#include <Core/NonCopyable.hpp>

#include <Memory/SharedPtr.hpp>
#include <Memory/UniquePtr.hpp>

#include <String/String.hpp>
#include <String/StringView.hpp>

#include <Templates/Expected.hpp>
#include <Templates/Vector.hpp>

namespace Lumen
{

class FShaderProgramLoaderState;

/**
 * @struct FShaderProgramLoaderConfig
 * @brief Services and shader search roots owned by one program loader.
 * @details SearchRoots are tried in order for a program's source files and appended to
 *          every compile input's include directories. The environment is the shared base
 *          each program's own defines and virtual includes overlay.
 */
struct SHADERCOMPILER_EXPORT FShaderProgramLoaderConfig final
{
    FShaderCompilerConfig Compiler;
    FShaderCompilerEnvironment Environment;
    TVector<FString> SearchRoots;
};

/** @brief Result of loading one program: the immutable set shared with the loader registry. */
using FShaderSetResult = TExpected<TSharedPtr<const FRenderShaderSet>, FShaderCompileError>;

/**
 * @brief Validates the built-in forward-pass interface of one compiled vertex/pixel pair.
 * @details Checks, in order: the `main` entry point of both stages; the vertex stage's
 *          `LumenForward` block (binding 0, instance `Frame`, members View/Projection/World
 *          as `mat4` at offsets 0/64/128 in one block; the pixel stage's block, when it
 *          declares any contracted member, must match the same layout);
 *          the vertex attributes (exactly location 0 `vec3` and location 1 `vec3`); and the
 *          varying match (every fragment input located and typed like a vertex output).
 *          The first failure is returned as one located `InvalidInput` error naming the
 *          program; extra block members after World are accepted, matching the Renderer
 *          contract that the forward pass writes only the first 192 bytes.
 */
[[nodiscard]] SHADERCOMPILER_EXPORT FShaderCompileStatus ValidateForwardShaderProgram (
    FStringView InProgramName, const FShaderCompileOutput &InVertex, const FShaderCompileOutput &InPixel ) noexcept;

/**
 * @class FShaderProgramLoader
 * @brief Stateful loader turning declarative programs into renderer shader sets.
 * @details Owns one FShaderCompiler (its cache lives as long as the loader does) and a
 *          registry of loaded sets keyed by program name. Single owner thread: the compiler
 *          cache is thread-safe, the registry is not; confine loads to the owning thread,
 *          typically engine startup, like FShaderProgramLibrary.
 */
class SHADERCOMPILER_EXPORT FShaderProgramLoader final : public FNonCopyable
{
public:

    explicit FShaderProgramLoader ( FShaderProgramLoaderConfig InConfig = {} ) noexcept;
    ~FShaderProgramLoader () noexcept;

public:

    /**
     * @brief Loads one program by name under the `<Name>.vert` / `<Name>.frag` convention.
     * @details Equivalent to LoadShaderSet(FShaderProgramDesc) with a default description
     *          carrying only the name; entry points default to "main".
     */
    [[nodiscard]] FShaderSetResult LoadShaderSet ( FStringView InProgramName ) noexcept;

    /**
     * @brief Loads one program by name, plus the renderer's forward-pass contract.
     * @details The reflected LumenForward must cover
     *          FRenderShaderSet::ForwardPassInlineConstantBytes; bytes beyond the threshold
     *          are accepted and never written by the forward pass.
     */
    [[nodiscard]] FShaderSetResult LoadForwardPassShaderSet ( FStringView InProgramName ) noexcept;

    /**
     * @brief Compiles one vertex/pixel program and registers its set under the program name.
     * @details Any inline-constant block is accepted; the description's TargetFormat is
     *          ignored (pipeline creation only). Use LoadForwardPassShaderSet for sets
     *          feeding the renderer's built-in forward pass.
     */
    [[nodiscard]] FShaderSetResult LoadShaderSet ( const FShaderProgramDesc &InProgram ) noexcept;

    /**
     * @brief Like LoadShaderSet(FShaderProgramDesc), plus the renderer's forward-pass contract.
     * @details The reflected LumenForward must cover
     *          FRenderShaderSet::ForwardPassInlineConstantBytes; bytes beyond the threshold
     *          are accepted and never written by the forward pass. The description's
     *          TargetFormat is ignored (pipeline creation only).
     */
    [[nodiscard]] FShaderSetResult LoadForwardPassShaderSet ( const FShaderProgramDesc &InProgram ) noexcept;

    /** @brief Returns the set registered for one program name, or an empty value when not loaded. */
    [[nodiscard]] TOptional<TSharedPtr<const FRenderShaderSet>> FindShaderSet ( FStringView InProgramName ) const noexcept;

    /** @brief Returns the deduplicated source dependencies recorded for one program, if loaded. */
    [[nodiscard]] TOptional<TVector<FString>> FindDependencies ( FStringView InProgramName ) const noexcept;

    /** @brief Forwards the owned compiler's cumulative cache statistics. */
    [[nodiscard]] FShaderCompileStats GetStats () const noexcept;

private:

    /** @brief Shared loading core of both public entry points; registers only on full success. */
    [[nodiscard]] FShaderSetResult LoadProgram ( const FShaderProgramDesc &InProgram, Bool bForwardPass ) noexcept;

    TUniquePtr<FShaderProgramLoaderState> State;
};

} // namespace Lumen
