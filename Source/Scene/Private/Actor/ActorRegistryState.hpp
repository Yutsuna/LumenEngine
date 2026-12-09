/**
 * @file ActorRegistryState.hpp
 * @brief Declares the state of the actor registry.
 */

#pragma once

#include <Actor/Actor.hpp>
#include <HAL/PlatformMutex.hpp>

namespace Lumen
{

/**
 * @struct FActorSlot
 * @brief A slot in the actor registry, holding an actor and its state.
 */
struct alignas( 64 ) FActorSlot
{
    Lumen::TAtomic<Lumen::UInt64> State   = { 0ULL };
    Lumen::TAtomic<Lumen::AActor *> Actor = { nullptr };
    Lumen::TAtomic<Lumen::Bool> Routable  = { false };
    Lumen::UInt32 NextFree                = 0U;
};

/**
 * @struct FActorChunk
 * @brief A chunk of actor slots in the registry.
 */
struct FActorChunk
{
    static constexpr Lumen::UInt32 ChunkBits = 10U;
    static constexpr Lumen::UInt32 ChunkSize = 1U << ChunkBits;
    static constexpr Lumen::UInt32 ChunkMask = ChunkSize - 1U;
    static constexpr Lumen::UInt32 MaxChunks = 1U << 14U;
    static constexpr Lumen::UInt32 MaxSlots  = ChunkSize * MaxChunks;

    FActorSlot Slots[ChunkSize];
};

/**
 * @struct FActorRegistryState
 * @brief The state of the actor registry, holding chunks and free slots.
 */
struct FActorRegistryState
{

public:

    ~FActorRegistryState () noexcept;

public:

    FActorSlot *FindSlot ( const UInt32 InSlotIndex ) noexcept;

    UInt32 AcquireSlot () noexcept;

public:

    HAL::FPlatformSpinLockMutex Lock;
    UInt32 NextSlot                                       = 1U;
    UInt32 FreeHead                                       = 0U;
    TAtomic<FActorChunk *> Chunks[FActorChunk::MaxChunks] = {};
};

} // namespace Lumen
