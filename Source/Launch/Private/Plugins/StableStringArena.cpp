/**
 * @file StableStringArena.cpp
 * @brief Stable chunked string storage.
 */

#include <Plugins/StableStringArena.hpp>

#include <Core/CoreTypes.hpp>

#include <cstring>

/**
 * Public
 */

Lumen::FStringView Lumen::Launch::FStableStringArena::Intern ( const FStringView InText ) noexcept
{
    if ( InText.empty() )
    {
        return {};
    }

    constexpr USize DefaultChunkSize = 4096ULL;
    const USize Required             = InText.size() + 1ULL;
    FChunk *Chunk                    = Chunks.empty() ? nullptr : Chunks.back().Get();

    if ( Chunk == nullptr or Chunk->Capacity - Chunk->Used < Required )
    {
        TUniquePtr<FChunk> NewChunk = MakeUnique<FChunk>();
        NewChunk->Capacity          = Required > DefaultChunkSize ? Required : DefaultChunkSize;
        NewChunk->Storage           = MakeUnique<AnsiChar[]>( NewChunk->Capacity );
        Chunk                       = NewChunk.Get();
        Chunks.push_back( std::move( NewChunk ) );
    }

    AnsiChar *const Destination = Chunk->Storage.Get() + Chunk->Used;
    std::memcpy( Destination, InText.data(), InText.size() );

    Destination[InText.size()] = '\0';
    Chunk->Used += Required;
    return { Destination, InText.size() };
}
