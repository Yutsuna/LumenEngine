/**
 * @file SlotStorageTests.cpp
 * @brief Unit tests for TSlotStorage lifetime and stale-handle handling.
 */

#include <Memory/SlotStorage.hpp>
#include <String/String.hpp>
#include <Templates/Vector.hpp>
#include <Tests/UnitTest.hpp>

#include <utility>

namespace Lumen
{

namespace
{

    struct FMoveOnlyValue final
    {
        FMoveOnlyValue ( const FMoveOnlyValue & )               = delete;
        FMoveOnlyValue &operator=( const FMoveOnlyValue & )     = delete;
        FMoveOnlyValue ( FMoveOnlyValue && ) noexcept           = default;
        FMoveOnlyValue &operator=( FMoveOnlyValue && ) noexcept = default;

        explicit FMoveOnlyValue ( const Int32 InValue ) noexcept : Value( InValue )
        {
        }

        Int32 Value = 0;
    };

    LUMEN_TEST( TSlotStorage, EmptyStorageReportsNoElement )
    {
        TSlotStorage<Int32> Storage;

        LUMEN_CHECK_TRUE( Storage.IsEmpty() );
        LUMEN_CHECK_EQ( Storage.GetSize(), 0U );
        LUMEN_CHECK_EQ( Storage.GetSlotCount(), 0U );
        LUMEN_CHECK_FALSE( Storage.Get( FSlotHandle{} ).HasValue() );
        LUMEN_CHECK_FALSE( Storage.Contains( FSlotHandle{} ) );
        LUMEN_CHECK_FALSE( Storage.Release( FSlotHandle{} ) );
        Storage.Clear();
        LUMEN_CHECK_TRUE( Storage.IsEmpty() );
    }

    LUMEN_TEST( TSlotStorage, AcquireAndGetRoundTrip )
    {
        TSlotStorage<FString> Storage;
        const FSlotHandle First  = Storage.Acquire( FString( "first" ) );
        const FSlotHandle Second = Storage.Emplace( "second" );

        LUMEN_CHECK_TRUE( First.IsValid() );
        LUMEN_CHECK_TRUE( Second.IsValid() );
        LUMEN_CHECK_EQ( First.Index, 0U );
        LUMEN_CHECK_EQ( Second.Index, 1U );
        LUMEN_CHECK_EQ( Storage.GetSize(), 2U );
        const TOptional<FString *> FirstValue = Storage.Get( First );
        LUMEN_CHECK_TRUE( FirstValue.HasValue() );
        LUMEN_CHECK_TRUE( **FirstValue == FString( "first" ) );

        const TOptional<FString *> SecondValue = Storage.Get( Second );
        LUMEN_CHECK_TRUE( SecondValue.HasValue() );
        LUMEN_CHECK_TRUE( **SecondValue == FString( "second" ) );

        **SecondValue = FString( "updated" );
        LUMEN_CHECK_TRUE( **SecondValue == FString( "updated" ) );
    }

    LUMEN_TEST( TSlotStorage, StaleAndForeignHandlesAreRejected )
    {
        TSlotStorage<Int32> Storage;
        const FSlotHandle Handle = Storage.Acquire( 7 );

        FSlotHandle WrongGeneration = Handle;
        ++WrongGeneration.Generation;
        LUMEN_CHECK_FALSE( Storage.Get( WrongGeneration ).HasValue() );
        LUMEN_CHECK_FALSE( Storage.Contains( WrongGeneration ) );
        LUMEN_CHECK_FALSE( Storage.Release( WrongGeneration ) );

        FSlotHandle OutOfRange{ .Index = 99U, .Generation = 1U };
        LUMEN_CHECK_FALSE( Storage.Get( OutOfRange ).HasValue() );
        LUMEN_CHECK_FALSE( Storage.Release( OutOfRange ) );

        LUMEN_CHECK_TRUE( Storage.Contains( Handle ) );
        LUMEN_CHECK_EQ( Storage.GetSize(), 1U );
    }

    LUMEN_TEST( TSlotStorage, ReleaseRecyclesSlotWithBumpedGeneration )
    {
        TSlotStorage<Int32> Storage;
        const FSlotHandle First  = Storage.Acquire( 10 );
        const FSlotHandle Second = Storage.Acquire( 20 );

        LUMEN_CHECK_TRUE( Storage.Release( First ) );
        LUMEN_CHECK_FALSE( Storage.Release( First ) );
        LUMEN_CHECK_FALSE( Storage.Get( First ).HasValue() );
        LUMEN_CHECK_EQ( Storage.GetSize(), 1U );
        LUMEN_CHECK_EQ( Storage.GetSlotCount(), 2U );

        const FSlotHandle Recycled = Storage.Acquire( 30 );
        LUMEN_CHECK_EQ( Recycled.Index, First.Index );
        LUMEN_CHECK_EQ( Recycled.Generation, First.Generation + 1U );
        LUMEN_CHECK_EQ( **Storage.Get( Recycled ), 30 );
        LUMEN_CHECK_EQ( **Storage.Get( Second ), 20 );
    }

    LUMEN_TEST( TSlotStorage, ReleaseRecyclesInLifoOrder )
    {
        TSlotStorage<Int32> Storage;
        const FSlotHandle First  = Storage.Acquire( 1 );
        const FSlotHandle Second = Storage.Acquire( 2 );
        const FSlotHandle Third  = Storage.Acquire( 3 );

        LUMEN_CHECK_TRUE( Storage.Release( First ) );
        LUMEN_CHECK_TRUE( Storage.Release( Second ) );

        LUMEN_CHECK_EQ( Storage.Acquire( 20 ).Index, Second.Index );
        LUMEN_CHECK_EQ( Storage.Acquire( 10 ).Index, First.Index );
        LUMEN_CHECK_EQ( **Storage.Get( Third ), 3 );
    }

    LUMEN_TEST( TSlotStorage, ClearInvalidatesEveryHandleAndReissuesAscending )
    {
        TSlotStorage<Int32> Storage;
        const FSlotHandle First  = Storage.Acquire( 1 );
        const FSlotHandle Second = Storage.Acquire( 2 );
        const USize SlotCount    = Storage.GetSlotCount();

        Storage.Clear();

        LUMEN_CHECK_TRUE( Storage.IsEmpty() );
        LUMEN_CHECK_EQ( Storage.GetSize(), 0U );
        LUMEN_CHECK_EQ( Storage.GetSlotCount(), SlotCount );
        LUMEN_CHECK_FALSE( Storage.Get( First ).HasValue() );
        LUMEN_CHECK_FALSE( Storage.Get( Second ).HasValue() );

        const FSlotHandle ReissuedFirst  = Storage.Acquire( 10 );
        const FSlotHandle ReissuedSecond = Storage.Acquire( 20 );
        LUMEN_CHECK_EQ( ReissuedFirst.Index, 0U );
        LUMEN_CHECK_EQ( ReissuedSecond.Index, 1U );
        LUMEN_CHECK_EQ( ReissuedFirst.Generation, First.Generation + 1U );
        LUMEN_CHECK_EQ( ReissuedSecond.Generation, Second.Generation + 1U );
    }

    LUMEN_TEST( TSlotStorage, ForEachAliveVisitsOnlyAliveSlotsInIndexOrder )
    {
        TSlotStorage<Int32> Storage;
        const FSlotHandle First  = Storage.Acquire( 10 );
        const FSlotHandle Second = Storage.Acquire( 20 );
        const FSlotHandle Third  = Storage.Acquire( 30 );
        LUMEN_CHECK_TRUE( Storage.Release( Second ) );

        TVector<UInt32> Indices;
        TVector<Int32> Values;
        Storage.ForEachAlive( [&Indices, &Values] ( const FSlotHandle &InHandle, Int32 &InValue ) noexcept
        {
            Indices.push_back( InHandle.Index );
            Values.push_back( InValue );
            InValue += 1;
        } );

        LUMEN_CHECK_EQ( Indices.size(), 2U );
        LUMEN_CHECK_EQ( Indices[0], First.Index );
        LUMEN_CHECK_EQ( Indices[1], Third.Index );
        LUMEN_CHECK_EQ( **Storage.Get( First ), 11 );
        LUMEN_CHECK_EQ( **Storage.Get( Third ), 31 );
    }

    LUMEN_TEST( TSlotStorage, ConstAccess )
    {
        TSlotStorage<Int32> Storage;
        const FSlotHandle Handle                = Storage.Acquire( 42 );
        const TSlotStorage<Int32> &ConstStorage = Storage;

        LUMEN_CHECK_TRUE( ConstStorage.Contains( Handle ) );
        LUMEN_CHECK_EQ( **ConstStorage.Get( Handle ), 42 );

        Int32 Total = 0;
        ConstStorage.ForEachAlive( [&Total] ( const FSlotHandle &, const Int32 &InValue ) noexcept
        {
            Total += InValue;
        } );
        LUMEN_CHECK_EQ( Total, 42 );
    }

    LUMEN_TEST( TSlotStorage, ReserveAndCapacityConstructor )
    {
        TSlotStorage<Int32> Reserved( 16U );
        LUMEN_CHECK_TRUE( Reserved.GetCapacity() >= 16U );
        LUMEN_CHECK_TRUE( Reserved.IsEmpty() );

        TSlotStorage<Int32> Storage;
        Storage.Reserve( 32U );
        LUMEN_CHECK_TRUE( Storage.GetCapacity() >= 32U );
        static_cast<void>( Storage.Acquire( 1 ) );
        LUMEN_CHECK_EQ( Storage.GetSlotCount(), 1U );
    }

    LUMEN_TEST( TSlotStorage, MoveOnlyValues )
    {
        TSlotStorage<FMoveOnlyValue> Storage;
        const FSlotHandle Handle = Storage.Emplace( 42 );

        LUMEN_CHECK_TRUE( Storage.Get( Handle ).HasValue() );
        LUMEN_CHECK_EQ( ( *Storage.Get( Handle ) )->Value, 42 );
        LUMEN_CHECK_TRUE( Storage.Release( Handle ) );
        LUMEN_CHECK_FALSE( Storage.Get( Handle ).HasValue() );
    }

    LUMEN_TEST( TSlotStorage, ManySlotsReuseReleasedIndices )
    {
        constexpr USize ValueCount = 512ULL;

        TSlotStorage<Int32> Storage( ValueCount );
        TVector<FSlotHandle> Handles;
        Handles.reserve( ValueCount );
        for ( USize Index = 0ULL; Index < ValueCount; ++Index )
        {
            Handles.push_back( Storage.Acquire( static_cast<Int32>( Index ) ) );
        }
        LUMEN_CHECK_EQ( Storage.GetSize(), ValueCount );

        for ( USize Index = 0ULL; Index < ValueCount; Index += 2ULL )
        {
            LUMEN_CHECK_TRUE( Storage.Release( Handles[Index] ) );
        }
        LUMEN_CHECK_EQ( Storage.GetSize(), ValueCount / 2ULL );

        for ( USize Index = 0ULL; Index < ValueCount / 2ULL; ++Index )
        {
            const FSlotHandle Handle = Storage.Acquire( static_cast<Int32>( Index ) );
            LUMEN_CHECK_EQ( Handle.Index % 2U, 0U );
        }
        LUMEN_CHECK_EQ( Storage.GetSize(), ValueCount );
        LUMEN_CHECK_EQ( Storage.GetSlotCount(), ValueCount );
    }

} // namespace

} // namespace Lumen
