/**
 * @file SharedReleaseDispatchTests.cpp
 * @brief Functional side of the Release-dispatch regression test (compile side: SharedReleaseDispatchRegistry.cpp).
 */

#include <Functional/Memory/SharedReleaseDispatchRegistry.hpp>
#include <Tests/UnitTest.hpp>

namespace Lumen
{

    LUMEN_TEST( SharedPtr_ReleaseDispatch, MixedSizeMakeSharedAllocationsDestroyCorrectly )
    {
        /**
         * INFO: Runtime side of the compile-time regression guard in SharedReleaseDispatchRegistry.cpp:
         *       the registry TU fails the Release build if Internal::ReleaseReferenceController ever
         *       becomes header-inline per type again. Here we only pin the lifetimes of the mixed-size
         *       entries (compact 88-byte controller vs large vector state) through the registry.
         */
        FReleaseDispatchState State;

        {
            FReleaseDispatchRegistry Registry;
            const FReleaseDispatchCompactHandle Compact = Registry.CreateCompact( State );
            const FReleaseDispatchLargeHandle Large     = Registry.CreateLarge( State );

            LUMEN_CHECK_EQ( State.Alive, 2 );
            LUMEN_CHECK_EQ( State.Constructed, 2 );
            LUMEN_CHECK_EQ( State.Destroyed, 0 );
            LUMEN_CHECK_EQ( Compact.Entry->Value, 11 );
            LUMEN_CHECK_EQ( Compact.Entry.GetSharedReferenceCount(), 2ULL );
            LUMEN_CHECK_EQ( Large.Entry.GetSharedReferenceCount(), 2ULL );
            LUMEN_CHECK_EQ( Large.Entry->Fourth.size(), 1ULL );
        }

        LUMEN_CHECK_EQ( State.Alive, 0 );
        LUMEN_CHECK_EQ( State.Destroyed, 2 );
    }

} // namespace Lumen
