/**
 * @file ShaderMemoryCache.cpp
 * @brief Implements the bounded in-memory shader cache.
 */

#include <ShaderCompiler/ShaderMemoryCache.hpp>

/**
 * Public
 */

Lumen::FShaderMemoryCache::FShaderMemoryCache ( const USize InMaxEntries ) noexcept
    : MaxEntries( InMaxEntries > 0U ? InMaxEntries : 1U )
{
    /* */
}

Lumen::TOptional<Lumen::FShaderCompileOutputRef> Lumen::FShaderMemoryCache::Find ( const UInt64 InKey ) const noexcept
{
    HAL::TSharedLock<HAL::FPlatformSharedMutex> Lock( Mutex );
    const auto Iterator = Entries.find( InKey );
    if ( Iterator == Entries.end() )
    {
        return {};
    }
    return TOptional<FShaderCompileOutputRef>( Iterator->second );
}

void Lumen::FShaderMemoryCache::Store ( const UInt64 InKey, FShaderCompileOutputRef InOutput ) noexcept
{
    HAL::TUniqueLock<HAL::FPlatformSharedMutex> Lock( Mutex );
    if ( Entries.contains( InKey ) )
    {
        Entries.insert_or_assign( InKey, std::move( InOutput ) );
        return;
    }
    Entries.emplace( InKey, std::move( InOutput ) );
    EvictionOrder.push_back( InKey );
    while ( EvictionOrder.size() > MaxEntries )
    {
        Entries.erase( EvictionOrder.front() );
        EvictionOrder.erase( EvictionOrder.begin() );
    }
}

void Lumen::FShaderMemoryCache::Clear () noexcept
{
    HAL::TUniqueLock<HAL::FPlatformSharedMutex> Lock( Mutex );
    Entries.clear();
    EvictionOrder.clear();
}
