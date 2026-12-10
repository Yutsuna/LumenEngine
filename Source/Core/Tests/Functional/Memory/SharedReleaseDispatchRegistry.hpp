/**
 * @file SharedReleaseDispatchRegistry.hpp
 * @brief Lease-shaped registry used by the Release-dispatch regression test (see the .cpp).
 */

#pragma once

#include <Memory/SharedPtr.hpp>
#include <String/String.hpp>
#include <Templates/Vector.hpp>

namespace Lumen
{

    /** @brief Lifetime bookkeeping for the release-dispatch regression types. */
    struct FReleaseDispatchState final
    {
        Int32 Alive       = 0;
        Int32 Constructed = 0;
        Int32 Destroyed   = 0;
    };

    /**
     * INFO: Compact lease-shaped state (material-lease geometry): the intrusive controller allocation
     *       is 88 bytes. Its destructor only touches the first members, so it fits any allocation.
     */
    struct FReleaseDispatchCompactState final
    {
        FReleaseDispatchCompactState ( FReleaseDispatchState &InState, const UInt64 InId, const Int32 InValue ) noexcept
            : State( &InState ), Id( InId ), Value( InValue )
        {
            ++State->Alive;
            ++State->Constructed;
        }

        ~FReleaseDispatchCompactState () noexcept
        {
            --State->Alive;
            ++State->Destroyed;
        }

        FReleaseDispatchState *State;
        UInt64 Id;
        FString Name;
        Int32 Value;
        Byte Padding[16]{};
    };

    /**
     * INFO: Large lease-shaped state (geometry-lease geometry, wider): several vector members whose
     *       destructors run at offsets past the compact controller allocation. If GCC ever pairs this
     *       destructor with the compact allocation again, the registry TU stops compiling in Release.
     */
    struct FReleaseDispatchLargeState final
    {
        FReleaseDispatchLargeState ( FReleaseDispatchState &InState, const UInt64 InId ) noexcept : State( &InState ), Id( InId )
        {
            ++State->Alive;
            ++State->Constructed;
        }

        ~FReleaseDispatchLargeState () noexcept
        {
            --State->Alive;
            ++State->Destroyed;
        }

        FReleaseDispatchState *State;
        UInt64 Id;
        TVector<UInt64> First;
        TVector<UInt64> Second;
        TVector<UInt64> Third;
        TVector<UInt64> Fourth;
    };

    /** @brief Lease handle wrapping the compact entry, returned by value like the asset handles. */
    struct FReleaseDispatchCompactHandle final
    {
        TSharedPtr<FReleaseDispatchCompactState> Entry;
    };

    /** @brief Lease handle wrapping the large entry, returned by value like the asset handles. */
    struct FReleaseDispatchLargeHandle final
    {
        TSharedPtr<FReleaseDispatchLargeState> Entry;
    };

    /**
     * INFO: Registry shaped like FEngineAssetRegistry: sibling member functions allocating the compact
     *       and large states, storing each entry in a member vector and returning it by value. The
     *       definitions live in their own TU with no callers visible, which is the context that used
     *       to trigger GCC speculative devirtualization across the pair (see the .cpp file brief).
     */
    class FReleaseDispatchRegistry final
    {
    public:

        FReleaseDispatchCompactHandle CreateCompact ( FReleaseDispatchState &InState ) noexcept;
        FReleaseDispatchLargeHandle CreateLarge ( FReleaseDispatchState &InState ) noexcept;

    private:

        TVector<TSharedPtr<FReleaseDispatchCompactState>> Compacts;
        TVector<TSharedPtr<FReleaseDispatchLargeState>> Larges;
    };

} // namespace Lumen
