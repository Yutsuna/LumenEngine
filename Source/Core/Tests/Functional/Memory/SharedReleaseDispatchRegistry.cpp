/**
 * @file SharedReleaseDispatchRegistry.cpp
 * @brief Allocation TU for the Release-dispatch regression test.
 * @details Deliberately separate from the test TU and containing no callers of CreateCompact/CreateLarge:
 *          compiled standalone like FEngineAssetRegistry.cpp, this is the shape that made GCC -O3
 *          speculative devirtualization pair the 88-byte compact controller allocation with the large
 *          state's vector destructors (-Werror=array-bounds). With Internal::ReleaseReferenceController
 *          defined out-of-line in Core this TU compiles clean; if the dispatch ever becomes
 *          header-inline per type again, this file fails the Release build.
 */

#include <Functional/Memory/SharedReleaseDispatchRegistry.hpp>

namespace Lumen
{

    FReleaseDispatchCompactHandle FReleaseDispatchRegistry::CreateCompact ( FReleaseDispatchState &InState ) noexcept
    {
        TSharedPtr<FReleaseDispatchCompactState> Entry = MakeShared<FReleaseDispatchCompactState>( InState, 7ULL, 11 );
        Entry->Name                                     = FString{ "compact" };
        Compacts.push_back( Entry );

        return FReleaseDispatchCompactHandle{ Entry };
    }

    FReleaseDispatchLargeHandle FReleaseDispatchRegistry::CreateLarge ( FReleaseDispatchState &InState ) noexcept
    {
        TSharedPtr<FReleaseDispatchLargeState> Entry = MakeShared<FReleaseDispatchLargeState>( InState, 9ULL );
        Entry->First.push_back( 1ULL );
        Entry->Second.push_back( 2ULL );
        Entry->Third.push_back( 3ULL );
        Entry->Fourth.push_back( 4ULL );
        Larges.push_back( Entry );

        return FReleaseDispatchLargeHandle{ Entry };
    }

} // namespace Lumen
