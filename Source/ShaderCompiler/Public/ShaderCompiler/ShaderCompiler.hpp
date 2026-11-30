/**
 * @file ShaderCompiler.hpp
 * @brief Synchronous, cached, backend-neutral shader compilation facade.
 */

#pragma once

#include <ShaderCompiler/ShaderCompilerInterface.hpp>
#include <ShaderCompiler/ShaderCompilerTypes.hpp>
#include <ShaderCompilerExport.hpp>

#include <Filesystem/IFileSystem.hpp>

#include <Memory/SharedPtr.hpp>
#include <Memory/UniquePtr.hpp>

namespace Lumen
{

class FShaderCompilerState;

/**
 * @struct FShaderCompilerConfig
 * @brief Replaceable services of one shader compiler instance.
 */
struct SHADERCOMPILER_EXPORT FShaderCompilerConfig final
{
    /** @brief Injected Core filesystem; null means the process-wide default filesystem. */
    TSharedPtr<Filesystem::IFileSystem> FileSystem;
    TSharedPtr<IShaderCompilerBackend> Backend;
    TSharedPtr<IShaderCompileCache> Cache;

    [[nodiscard]] Filesystem::IFileSystem &GetFileSystem () const noexcept;
};

/** @brief Creates the GLSL-source backend (text is handed to the driver unchanged). */
[[nodiscard]] SHADERCOMPILER_EXPORT TSharedPtr<IShaderCompilerBackend> MakeShaderSourceBackend () noexcept;

/** @brief Creates a bounded, content-addressed in-memory cache. */
[[nodiscard]] SHADERCOMPILER_EXPORT TSharedPtr<IShaderCompileCache> MakeShaderMemoryCache ( USize InMaxEntries = 512U ) noexcept;

/**
 * @class FShaderCompiler
 * @brief Synchronous, cached, backend-neutral shader compilation facade.
 */
class SHADERCOMPILER_EXPORT FShaderCompiler final
{
public:

    explicit FShaderCompiler ( FShaderCompilerConfig InConfig = {} ) noexcept;
    ~FShaderCompiler () noexcept;

    FShaderCompiler ( const FShaderCompiler & )           = delete;
    FShaderCompiler &operator=( const FShaderCompiler & ) = delete;

    /** @brief Preprocesses, reflects and compiles one shader. */
    [[nodiscard]] FShaderCompileResult Compile ( const FShaderCompileInput &InInput ) noexcept;

    /** @brief Returns cumulative preprocessing and translation statistics. */
    [[nodiscard]] FShaderCompileStats GetAggregateStats () const noexcept;

    /** @brief Drops every cached compilation result. */
    void ClearCache () noexcept;

private:

    TUniquePtr<FShaderCompilerState> State;
};

} // namespace Lumen
