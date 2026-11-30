/**
 * @file ShaderMemoryCache.hpp
 * @brief Bounded content-addressed in-memory shader cache.
 */

#pragma once

#include <HAL/LockGuard.hpp>
#include <HAL/PlatformMutex.hpp>

#include <ShaderCompiler/ShaderCompilerInterface.hpp>

namespace Lumen
{

/**
 * @class FShaderMemoryCache
 * @brief Bounded, thread-safe in-memory compile cache.
 */
class FShaderMemoryCache final : public IShaderCompileCache
{
public:

    explicit FShaderMemoryCache ( USize InMaxEntries ) noexcept;

    [[nodiscard]] TOptional<FShaderCompileOutputRef> Find ( UInt64 InKey ) const noexcept override;
    void Store ( UInt64 InKey, FShaderCompileOutputRef InOutput ) noexcept override;
    void Clear () noexcept override;

private:

    mutable HAL::FPlatformSharedMutex Mutex;
    TMap<UInt64, FShaderCompileOutputRef> Entries;
    TVector<UInt64> EvictionOrder;
    USize MaxEntries;
};

} // namespace Lumen
