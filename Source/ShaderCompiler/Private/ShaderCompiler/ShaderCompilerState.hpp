/**
 * @file ShaderCompilerState.hpp
 * @brief Private state of the synchronous shader compilation facade.
 */

#pragma once

#include <HAL/LockGuard.hpp>
#include <HAL/PlatformMutex.hpp>
#include <Templates/Hash.hpp>

#include <ShaderCompiler/Parser/ShaderPreprocessor.hpp>
#include <ShaderCompiler/Parser/ShaderReflection.hpp>
#include <ShaderCompiler/ShaderCompiler.hpp>

namespace Lumen
{

/**
 * @class FShaderCompilerState
 * @brief Synchronous compilation state shared by one compiler facade.
 */
class FShaderCompilerState final
{
public:

    explicit FShaderCompilerState ( FShaderCompilerConfig InConfig ) noexcept;

    [[nodiscard]] FShaderCompileResult Compile ( const FShaderCompileInput &InInput ) noexcept;
    [[nodiscard]] FShaderCompileStats GetAggregateStats () const noexcept;
    void ClearCache () noexcept;

private:

    [[nodiscard]] UInt64 ComputeCacheKey ( const FShaderCompileInput &InInput,
                                           const FShaderPreprocessOutput &InPreprocessed ) const noexcept;

    void RecordCacheAccess ( Bool bInHit ) noexcept;
    void
    RecordTimings ( Float64 InPreprocessSeconds, Float64 InTranslateSeconds, USize InSourceBytes, USize InOutputBytes ) noexcept;

private:

    FShaderCompilerConfig Config;
    mutable HAL::FPlatformSharedMutex Mutex;
    FShaderCompileStats Aggregate;
    FShaderPreprocessor Preprocessor;
};

} // namespace Lumen
