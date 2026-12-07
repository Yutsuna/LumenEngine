/**
 * @file SlotStorage.hpp
 * @brief Declaration of the generational slot storage container.
 */

#pragma once

#include <Core/CoreDefinitions.hpp>
#include <Core/CoreTypes.hpp>
#include <Core/NonCopyable.hpp>

#include <Templates/Optional.hpp>
#include <Templates/Vector.hpp>

#include <utility>

namespace Lumen
{

inline constexpr UInt32 InvalidSlotIndex = 0xFFFFFFFFU;

/**
 * @struct FSlotHandle
 * @brief Index and generation identifying one slot of a TSlotStorage.
 * @details A handle stays valid only while its slot is alive and unreused: releasing a slot
 *          bumps its generation, so every previously issued handle for that index goes stale.
 */
struct FSlotHandle final
{
    UInt32 Index      = InvalidSlotIndex;
    UInt32 Generation = 0U;

    [[nodiscard]] constexpr Bool IsValid () const noexcept
    {
        return Index != InvalidSlotIndex and Generation != 0U;
    }

    friend constexpr auto operator<=>( const FSlotHandle &, const FSlotHandle & ) = default;
};

/**
 * @class TSlotStorage
 * @brief Dense slot storage addressed by generational handles, with intrusive free-list reuse.
 * @details Each slot packs its value, generation, and free-list link in one cache line. Slots
 *          are recycled LIFO; `Clear` bumps every generation and relinks the free list so the
 *          next acquisitions come back in ascending index order. Pointers returned by `Get`
 *          stay valid until the next `Emplace`, `Release`, or `Clear` (which may grow the
 *          backing vector). Not thread-safe: synchronize externally when shared.
 * @tparam TValue Stored value type.
 * @tparam THandle Handle type with `UInt32 Index` and `UInt32 Generation` fields,
 *         aggregate-constructible from `( Index, Generation )` in that order.
 */
template <typename TValue, typename THandle = FSlotHandle> class TSlotStorage final : public FNonCopyable
{
public:

    TSlotStorage () noexcept = default;

    /** @brief Reserves storage for InCapacity slots without inserting any. */
    explicit TSlotStorage ( USize InCapacity ) noexcept;

    /** @brief Constructs a value in a free or fresh slot and returns its handle. */
    template <typename... ArgumentTypes> [[nodiscard]] THandle Emplace ( ArgumentTypes &&...InArguments ) noexcept;

    /** @brief Moves InValue into a free or fresh slot and returns its handle. */
    [[nodiscard]] THandle Acquire ( TValue InValue ) noexcept;

    /** @brief Destroys the handled value and frees its slot. Returns false when the handle is stale. */
    [[nodiscard]] Bool Release ( THandle InHandle ) noexcept;

    /** @return Pointer to the handled value, or an empty optional when the handle is stale. */
    [[nodiscard]] TOptional<TValue *> Get ( THandle InHandle ) noexcept;
    [[nodiscard]] TOptional<const TValue *> Get ( THandle InHandle ) const noexcept;

    [[nodiscard]] Bool Contains ( THandle InHandle ) const noexcept;
    [[nodiscard]] Bool IsEmpty () const noexcept;

    /** @return Number of alive values. */
    [[nodiscard]] USize GetSize () const noexcept;

    /** @return Number of allocated slots, alive or free. */
    [[nodiscard]] USize GetSlotCount () const noexcept;

    /** @return Number of slots the backing vector can hold without growing. */
    [[nodiscard]] USize GetCapacity () const noexcept;

    /** @brief Reserves storage for at least InCapacity slots. */
    void Reserve ( USize InCapacity ) noexcept;

    /** @brief Destroys every value, bumps every generation, and retains the reserved storage. */
    void Clear () noexcept;

    /** @brief Calls InFunc( Handle, Value ) for every alive slot, in ascending index order. */
    template <typename TFunc> void ForEachAlive ( TFunc &&InFunc ) noexcept;
    template <typename TFunc> void ForEachAlive ( TFunc &&InFunc ) const noexcept;

private:

    struct FSlot final
    {
        TOptional<TValue> Value;
        UInt32 Generation = 1U;
        UInt32 NextFree   = InvalidSlotIndex;
    };

    [[nodiscard]] FSlot *FindSlot ( THandle InHandle ) noexcept;
    [[nodiscard]] const FSlot *FindSlot ( THandle InHandle ) const noexcept;

    static constexpr UInt32 NextGeneration ( UInt32 InGeneration ) noexcept
    {
        const UInt32 Next = InGeneration + 1U;
        return Next != 0U ? Next : 1U;
    }

    TVector<FSlot> Slots;
    UInt32 FreeHead  = InvalidSlotIndex;
    USize AliveCount = 0ULL;
};

} // namespace Lumen

#include "Inline/SlotStorage.inl"
