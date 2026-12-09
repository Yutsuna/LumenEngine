/**
 * @file ActorRegistryState.cpp
 * @brief Implementation of FActorRegistryState.
 */

#include <Actor/ActorRegistryState.hpp>
#include <HAL/LockGuard.hpp>

/**
 * Public
 */

Lumen::FActorRegistryState::~FActorRegistryState () noexcept
{
    for ( UInt32 ChunkIndex = 0U; ChunkIndex < FActorChunk::MaxChunks; ++ChunkIndex )
    {
        if ( FActorChunk *const Chunk = Chunks[ChunkIndex].load( std::memory_order_acquire ) )
        {
            delete Chunk;
            Chunks[ChunkIndex].store( nullptr, std::memory_order_relaxed );
        }
    }
}

/* */

Lumen::FActorSlot *Lumen::FActorRegistryState::FindSlot ( const UInt32 InSlotIndex ) noexcept
{
    const UInt32 ChunkIndex = InSlotIndex >> FActorChunk::ChunkBits;

    if ( InSlotIndex == 0U or ChunkIndex >= FActorChunk::MaxChunks ) [[unlikely]]
    {
        return nullptr;
    }

    FActorChunk *const Chunk = Chunks[ChunkIndex].load( std::memory_order_acquire );
    return Chunk != nullptr ? &Chunk->Slots[InSlotIndex & FActorChunk::ChunkMask] : nullptr;
}

/* */

Lumen::UInt32 Lumen::FActorRegistryState::AcquireSlot () noexcept
{
    const HAL::TLockGuard<HAL::FPlatformSpinLockMutex> Guard( Lock );

    if ( const UInt32 Recycled = FreeHead; Recycled != 0U )
    {
        FActorSlot *const RecycledSlot = FindSlot( Recycled );
        if ( RecycledSlot == nullptr ) [[unlikely]]
        {
            return 0U;
        }
        FreeHead = RecycledSlot->NextFree;
        return Recycled;
    }

    if ( NextSlot >= FActorChunk::MaxSlots )
    {
        return 0U;
    }

    const UInt32 FreshSlot               = NextSlot;
    TAtomic<FActorChunk *> &ChunkPointer = Chunks[FreshSlot >> FActorChunk::ChunkBits];

    if ( ChunkPointer.load( std::memory_order_relaxed ) == nullptr )
    {
        FActorChunk *const NewChunk = new ( std::nothrow ) FActorChunk();
        if ( NewChunk == nullptr ) [[unlikely]]
        {
            return 0U;
        }

        ChunkPointer.store( NewChunk, std::memory_order_release );
    }

    ++NextSlot;
    return FreshSlot;
}
