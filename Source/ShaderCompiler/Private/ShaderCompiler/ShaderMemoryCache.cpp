/**
 * @file ShaderMemoryCache.cpp
 * @brief Implements the shader cache adapter over Core's bounded cache.
 */

#include <ShaderCompiler/ShaderMemoryCache.hpp>

/**
 * Public
 */

Lumen::FShaderMemoryCache::FShaderMemoryCache ( const USize InMaxEntries ) noexcept : Cache( InMaxEntries )
{
    /* */
}

Lumen::TOptional<Lumen::FShaderCompileOutputRef> Lumen::FShaderMemoryCache::Find ( const UInt64 InKey ) const noexcept
{
    return Cache.Find( InKey );
}

void Lumen::FShaderMemoryCache::Store ( const UInt64 InKey, FShaderCompileOutputRef InOutput ) noexcept
{
    Cache.Store( InKey, std::move( InOutput ) );
}

void Lumen::FShaderMemoryCache::Clear () noexcept
{
    Cache.Clear();
}
