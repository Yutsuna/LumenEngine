/**
 * @file ShaderMemoryCache.hpp
 * @brief Adapter exposing Core's bounded cache through the shader cache interface.
 */

#pragma once

#include <Memory/Cache.hpp>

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

    mutable TCache<UInt64, FShaderCompileOutput> Cache;
};

} // namespace Lumen
