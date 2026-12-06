/**
 * @file ShaderCompiler.hpp
 * @brief Synchronous, cached, backend-neutral shader compilation facade.
 */

#pragma once

#include <ShaderCompiler/ShaderCompilerInterface.hpp>
#include <ShaderCompiler/ShaderCompilerTypes.hpp>
#include <ShaderCompilerExport.hpp>

#include <Core/NonCopyable.hpp>

#include <Filesystem/IFileSystem.hpp>

#include <Memory/Cache.hpp>
#include <Memory/UniquePtr.hpp>

namespace Lumen
{

class FShaderCompilerState;

/**
 * @class FShaderCompileCache
 * @brief Thread-safe in-memory cache of immutable compiled shaders.
 */
using FShaderCompileCache = TCache<UInt64, FShaderCompileOutput>;

/**
 * @struct FShaderCompilerConfig
 * @brief Replaceable services of one shader compiler instance.
 */
struct SHADERCOMPILER_EXPORT FShaderCompilerConfig final
{
    TSharedPtr<Filesystem::IFileSystem> FileSystem;
    TSharedPtr<IShaderCompilerBackend> Backend;
    TSharedPtr<FShaderCompileCache> Cache;

    [[nodiscard]] Filesystem::IFileSystem &GetFileSystem () const noexcept;
};

/**
 * @brief Creates a new GLSL-source backend.
 * @return A new GLSL-source backend.
 */
[[nodiscard]] SHADERCOMPILER_EXPORT TSharedPtr<IShaderCompilerBackend> MakeShaderSourceBackend () noexcept;

/**
 * @class FShaderCompiler
 * @brief Synchronous, cached, backend-neutral shader compilation facade.
 */
class SHADERCOMPILER_EXPORT FShaderCompiler final : public FNonCopyable
{
public:

    explicit FShaderCompiler ( FShaderCompilerConfig InConfig = {} ) noexcept;
    ~FShaderCompiler () noexcept;

public:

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
