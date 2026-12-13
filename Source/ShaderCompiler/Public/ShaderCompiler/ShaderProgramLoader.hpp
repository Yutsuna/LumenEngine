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
 * @details Stages are read from StageFiles or scanned under ProgramsDirectory and classified strictly
 *          by compiled stage and reflected storage-buffer bindings (zero shader filenames in C++).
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

using FShaderSetResult            = TExpected<TSharedPtr<const FRenderShaderSet>, FShaderCompileError>;
using FPathTracingShaderSetResult = TExpected<TSharedPtr<const FRenderPathTracingShaderSet>, FShaderCompileError>;

[[nodiscard]] SHADERCOMPILER_EXPORT FShaderCompileStatus ValidateForwardShaderProgram (
    FStringView InProgramName, const FShaderCompileOutput &InVertex, const FShaderCompileOutput &InPixel ) noexcept;

/**
 * @brief Validates the compiled vertex, accumulation and resolve stages of a path tracing program.
 */
[[nodiscard]] SHADERCOMPILER_EXPORT FShaderCompileStatus
ValidatePathTracingShaderProgram ( FStringView InProgramName,
                                   const FPathTracingProgramDesc &InDesc,
                                   const FShaderCompileOutput &InVertex,
                                   const FShaderCompileOutput &InAccumulatePixel,
                                   const FShaderCompileOutput &InResolvePixel ) noexcept;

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

    /** @brief Compiles, validates and caches a three-stage path tracing shader set. */
    [[nodiscard]] FPathTracingShaderSetResult LoadPathTracingShaderSet ( const FPathTracingProgramDesc &InProgram ) noexcept;

    [[nodiscard]] TOptional<TSharedPtr<const FRenderShaderSet>> FindShaderSet ( FStringView InProgramName ) const noexcept;
    [[nodiscard]] TOptional<TSharedPtr<const FRenderPathTracingShaderSet>>
    FindPathTracingShaderSet ( FStringView InProgramName ) const noexcept;

    [[nodiscard]] TOptional<TVector<FString>> FindDependencies ( FStringView InProgramName ) const noexcept;
    [[nodiscard]] FShaderCompileStats GetStats () const noexcept;

private:

    [[nodiscard]] FShaderSetResult LoadProgram ( const FShaderProgramDesc &InProgram, Bool bForwardPass ) noexcept;

    TUniquePtr<FShaderProgramLoaderState> State;
};

} // namespace Lumen
