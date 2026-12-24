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
#include <Templates/Map.hpp>
#include <Templates/Vector.hpp>

namespace Lumen
{

class FShaderProgramLoaderState;

/**
 * @struct FShaderProgramLoaderConfig
 * @brief Services and shader search roots owned by one program loader.
 */
struct SHADERCOMPILER_EXPORT FShaderProgramLoaderConfig final
{
    FShaderCompilerConfig Compiler;
    FShaderCompilerEnvironment Environment;
    TVector<FString> SearchRoots;
};

/**
 * @struct FPathTracingProgramDesc
 * @brief Declarative request to compile the packaged path tracing stages via FShaderCompiler.
 * @details Stages are read from StageFiles or scanned under ProgramsDirectory and classified strictly by
 *          compiled stage and, for compute stages, by the kernel they declare (zero shader filenames in C++).
 */
struct SHADERCOMPILER_EXPORT FPathTracingProgramDesc final
{
    FString Name;
    FString ProgramsDirectory;
    TVector<FString> StageFiles;
    FString EntryPoint              = "main";
    FString InlineBlockName         = "LumenPathTracingFrame";
    FString InlineBlockInstance     = "Frame";
    UInt32 InlineBlockBinding       = 0U;
    UInt32 MinInlineConstantBytes   = FRenderPathTracingShaderSet::ExpectedInlineConstantBytes;
    UInt32 ExpectedSceneBufferCount = FRenderPathTracingShaderSet::ExpectedSceneBufferCount;
    TVector<FString> IncludeDirectories;
    TMap<FString, FString> Defines;
    TMap<FString, FString> VirtualIncludes;
};

/**
 * @struct FPathTracingStages
 * @brief Compiled stages of a path tracing program: one vertex, one pixel and every compute kernel.
 */
struct SHADERCOMPILER_EXPORT FPathTracingStages final
{
    FShaderCompileOutputRef Vertex;
    FShaderCompileOutputRef PresentPixel;
    /** Compute stages indexed by EPathTracingKernel. */
    TArray<FShaderCompileOutputRef, FRenderPathTracingShaderSet::KernelCount> Kernels{};
};

/**
 * @struct FDirectoryProgramDesc
 * @brief Graphics program compiled from the stages found under ProgramsDirectory.
 * @details Exactly one vertex and one pixel stage must be present; they are classified by compiled
 *          stage, never by file name (zero shader filenames in consumer C++). A non-empty
 *          InlineBlockName makes both stages declare that inline-constants block (instance, binding
 *          and a minimum size are then enforced); an empty one leaves the block unchecked.
 */
struct SHADERCOMPILER_EXPORT FDirectoryProgramDesc final
{
    FString Name;
    FString ProgramsDirectory;
    FString EntryPoint = "main";
    FString InlineBlockName;
    FString InlineBlockInstance;
    UInt32 InlineBlockBinding = 0U;
    USize InlineBlockSize     = 0ULL;
    TVector<FString> IncludeDirectories;
    TMap<FString, FString> Defines;
    TMap<FString, FString> VirtualIncludes;
};

/**
 * @struct FRasterProgramDesc
 * @brief Declarative request to compile the programs of the raster technique found under ProgramsDirectory.
 * @details A stage belongs to every program it declares with `#pragma lumen_program <Name>` (zero shader filenames in
 *          C++). What each program must declare is FRenderRasterShaderSet::ProgramContracts.
 */
struct SHADERCOMPILER_EXPORT FRasterProgramDesc final
{
    FString Name;
    FString ProgramsDirectory   = "Lumen/Raster/Programs"; /**< Where the engine packages its programs. */
    FString EntryPoint          = "main";
    FString InlineBlockName     = "LumenRasterFrame";
    FString InlineBlockInstance = "Frame";
    UInt32 InlineBlockBinding   = 0U;
    TVector<FString> IncludeDirectories;
    TMap<FString, FString> Defines;
    TMap<FString, FString> VirtualIncludes;
};

/**
 * @struct FRasterProgramStages
 * @brief Compiled stages of one raster program.
 */
struct SHADERCOMPILER_EXPORT FRasterProgramStages final
{
    FShaderCompileOutputRef Vertex;
    FShaderCompileOutputRef Pixel;
};

using FShaderSetResult            = TExpected<TSharedPtr<const FRenderShaderSet>, FShaderCompileError>;
using FRasterShaderSetResult      = TExpected<TSharedPtr<const FRenderRasterShaderSet>, FShaderCompileError>;
using FPathTracingShaderSetResult = TExpected<TSharedPtr<const FRenderPathTracingShaderSet>, FShaderCompileError>;

[[nodiscard]] SHADERCOMPILER_EXPORT FShaderCompileStatus ValidateForwardShaderProgram (
    FStringView InProgramName, const FShaderCompileOutput &InVertex, const FShaderCompileOutput &InPixel ) noexcept;

/**
 * @brief Validates the compiled stages of a path tracing program; every one of them must be present.
 */
[[nodiscard]] SHADERCOMPILER_EXPORT FShaderCompileStatus ValidatePathTracingShaderProgram (
    FStringView InProgramName, const FPathTracingProgramDesc &InDesc, const FPathTracingStages &InStages ) noexcept;

/**
 * @brief Validates the compiled vertex and pixel stages of a directory program against its description.
 */
[[nodiscard]] SHADERCOMPILER_EXPORT FShaderCompileStatus ValidateDirectoryShaderProgram (
    const FDirectoryProgramDesc &InDesc, const FShaderCompileOutput &InVertex, const FShaderCompileOutput &InPixel ) noexcept;

/**
 * @brief Validates the compiled stages of one raster program against the contract of InProgram.
 */
[[nodiscard]] SHADERCOMPILER_EXPORT FShaderCompileStatus ValidateRasterShaderProgram (
    const FRasterProgramDesc &InDesc, ERenderRasterProgram InProgram, const FRasterProgramStages &InStages ) noexcept;

/**
 * @class FShaderProgramLoader
 * @brief Stateful loader turning declarative programs into renderer shader sets.
 */
class SHADERCOMPILER_EXPORT FShaderProgramLoader final : public FNonCopyable
{
public:

    explicit FShaderProgramLoader ( FShaderProgramLoaderConfig InConfig = {} ) noexcept;
    ~FShaderProgramLoader () noexcept;

public:

    [[nodiscard]] FShaderSetResult LoadShaderSet ( FStringView InProgramName ) noexcept;
    [[nodiscard]] FShaderSetResult LoadForwardPassShaderSet ( FStringView InProgramName ) noexcept;
    [[nodiscard]] FShaderSetResult LoadShaderSet ( const FShaderProgramDesc &InProgram ) noexcept;
    [[nodiscard]] FShaderSetResult LoadForwardPassShaderSet ( const FShaderProgramDesc &InProgram ) noexcept;

    /**
     * @brief Scans InProgram.ProgramsDirectory, compiles its vertex and pixel stages and registers the set by name.
     * @details The result is findable through FindShaderSet / FindDependencies like any generic program.
     */
    [[nodiscard]] FShaderSetResult LoadDirectoryProgram ( const FDirectoryProgramDesc &InProgram ) noexcept;

    /** @brief Compiles, validates and caches the raster shader set: every program of ERenderRasterProgram. */
    [[nodiscard]] FRasterShaderSetResult LoadRasterShaderSet ( const FRasterProgramDesc &InProgram ) noexcept;

    /** @brief Compiles, validates and caches a path tracing shader set: fullscreen vertex, present pixel, compute kernels. */
    [[nodiscard]] FPathTracingShaderSetResult LoadPathTracingShaderSet ( const FPathTracingProgramDesc &InProgram ) noexcept;

    [[nodiscard]] TOptional<TSharedPtr<const FRenderShaderSet>> FindShaderSet ( FStringView InProgramName ) const noexcept;
    [[nodiscard]] TOptional<TSharedPtr<const FRenderRasterShaderSet>>
    FindRasterShaderSet ( FStringView InProgramName ) const noexcept;
    [[nodiscard]] TOptional<TSharedPtr<const FRenderPathTracingShaderSet>>
    FindPathTracingShaderSet ( FStringView InProgramName ) const noexcept;

    [[nodiscard]] TOptional<TVector<FString>> FindDependencies ( FStringView InProgramName ) const noexcept;
    [[nodiscard]] FShaderCompileStats GetStats () const noexcept;

private:

    [[nodiscard]] FShaderSetResult LoadProgram ( const FShaderProgramDesc &InProgram, Bool bForwardPass ) noexcept;

    TUniquePtr<FShaderProgramLoaderState> State;
};

} // namespace Lumen
