/**
 * @file RHIMemoryReservationTests.cpp
 * @brief Tests the bytes a live resource holds in a budget.
 */

#include <RHI/Memory/RHIMemoryReservation.hpp>
#include <Tests/UnitTest.hpp>

namespace Lumen
{

namespace RHI
{

    LUMEN_TEST( RHIMemoryReservation, HoldsItsBytesUntilItIsDestroyed )
    {
        const TSharedRef<FRHIMemoryBudget> Budget = MakeShared<FRHIMemoryBudget>( 64ULL );
        {
            const FRHIMemoryReservation First( Budget, ERHIMemoryClass::DeviceLocal, 16ULL );
            LUMEN_CHECK_EQ( Budget->GetUsed(), 16ULL );
            const FRHIMemoryReservation Second( Budget, ERHIMemoryClass::DeviceLocal, 32ULL );
            LUMEN_CHECK_EQ( Budget->GetUsed(), 48ULL );
        }
        LUMEN_CHECK_EQ( Budget->GetUsed(), 0ULL );
    }

    LUMEN_TEST( RHIMemoryReservation, CountsNeitherSystemMemoryNorWhatTheBudgetRefuses )
    {
        const TSharedRef<FRHIMemoryBudget> Budget = MakeShared<FRHIMemoryBudget>( 64ULL );
        {
            const FRHIMemoryReservation Upload( Budget, ERHIMemoryClass::Upload, 16ULL );
            const FRHIMemoryReservation Readback( Budget, ERHIMemoryClass::Readback, 16ULL );
            const FRHIMemoryReservation TooLarge( Budget, ERHIMemoryClass::DeviceLocal, 65ULL );
            const FRHIMemoryReservation WithoutBudget( {}, ERHIMemoryClass::DeviceLocal, 16ULL );
            LUMEN_CHECK_EQ( Budget->GetUsed(), 0ULL );
        }
        LUMEN_CHECK_EQ( Budget->GetUsed(), 0ULL );
    }

} // namespace RHI

} // namespace Lumen
