/**
 * @file ExpectedTests.cpp
 * @brief Unit tests for TExpected and the result propagation macros
 */

#include <Concepts/SameAs.hpp>
#include <String/String.hpp>
#include <Templates/Expected.hpp>
#include <Templates/Optional.hpp>
#include <Tests/UnitTest.hpp>

#include <concepts>
#include <type_traits>
#include <utility>

namespace Lumen
{

namespace
{

    /**
     * Test Data
     */

    /** NOLINTNEXTLINE */
    enum class EExpectedTestError
    {
        ErrorA = 100,
        ErrorB = 200,
    };

    struct FCopyFailure
    {
    };

    struct FThrowingCopyState
    {
        Bool bThrow = false;
    };

    class FThrowingCopy
    {
    public:

        FThrowingCopy ( FThrowingCopyState &InState, const Int32 InValue ) noexcept : State( &InState ), Value( InValue )
        {
            /** Empty */
        }

        FThrowingCopy ( const FThrowingCopy &Other ) : State( Other.State ), Value( Other.Value )
        {
            if ( State->bThrow )
            {
                throw FCopyFailure{};
            }
        }

        FThrowingCopy ( FThrowingCopy && ) noexcept                = default;
        FThrowingCopy &operator=( const FThrowingCopy & ) noexcept = default;
        FThrowingCopy &operator=( FThrowingCopy && ) noexcept      = default;

        [[nodiscard]] Int32 GetValue () const noexcept
        {
            return Value;
        }

    private:

        FThrowingCopyState *State;
        Int32 Value;
    };

    static_assert( std::is_trivially_copy_constructible_v<TExpected<Int32, Int32>> );
    static_assert( std::is_trivially_move_constructible_v<TExpected<Int32, Int32>> );
    static_assert( std::is_trivially_copy_assignable_v<TExpected<Int32, Int32>> );
    static_assert( std::is_trivially_move_assignable_v<TExpected<Int32, Int32>> );
    static_assert( std::is_trivially_destructible_v<TExpected<Int32, Int32>> );
    static_assert( std::is_trivially_copyable_v<TExpected<Int32, Int32>> );
    static_assert( std::is_trivially_copyable_v<TExpected<void, Int32>> );
    static_assert( not std::is_trivially_copyable_v<TExpected<FString, FString>> );
    static_assert( sizeof( TExpected<Int32, Int32> ) == 2U * sizeof( Int32 ) );
    static_assert( sizeof( TExpected<void, Int32> ) == 2U * sizeof( Int32 ) );
    static_assert( std::same_as<decltype( Internal::UnpackResult( std::declval<TExpected<Int32, Int32> &>() ) ), Int32 &> );
    static_assert( std::same_as<decltype( Internal::UnpackResult( std::declval<TExpected<Int32, Int32> &&>() ) ), Int32 &&> );
    static_assert(
        std::same_as<decltype( Internal::UnpackResult( std::declval<TExpected<void, Int32> &>() ) ), Internal::FExpectVoid> );

    /** @brief Error implicitly convertible to the target error: exercises the generic ConvertError fallback. */
    struct FConvertibleError
    {
        constexpr operator Int32 () const noexcept
        {
            return 77;
        }
    };

    /** @brief Source error for a cross-layer ADL ConvertError overload. */
    struct FSourceError
    {
        Int32 Code;
    };

    /** @brief Target error produced by the ADL ConvertError overload. */
    struct FTargetError
    {
        Int32 Code;
    };

    /** @brief Non-template ADL overload: found from the error type's namespace, not by ordinary lookup. */
    constexpr FTargetError ConvertError ( Internal::TErrorTag<FTargetError>, const FSourceError &InError ) noexcept
    {
        return FTargetError{ InError.Code + 1 };
    }

    static_assert( CErrorConvertibleTo<FConvertibleError, Int32> );
    static_assert( CErrorConvertibleTo<FSourceError, FTargetError> );

    TExpected<void, EExpectedTestError> MutateThroughExpect ( TExpected<FString, EExpectedTestError> &Expected )
    {
        LUMEN_EXPECT( Value, Expected );
        Value.append( "-updated" );
        return {};
    }

    TExpected<Int32, EExpectedTestError> ExpectValue ( const TExpected<Int32, EExpectedTestError> &InExpected )
    {
        LUMEN_EXPECT( Value, InExpected );
        return Value + 1;
    }

    TExpected<FString, EExpectedTestError> MoveThroughExpect ( TExpected<FString, EExpectedTestError> &&InExpected )
    {
        LUMEN_EXPECT( Value, std::move( InExpected ) );
        return std::move( Value );
    }

    TExpected<void, EExpectedTestError> ExpectVoid ( const TExpected<void, EExpectedTestError> &InExpected )
    {
        LUMEN_TRY( InExpected );
        return {};
    }

    TExpected<Int32, Int32> PropagateConvertibleError ( const TExpected<Int32, FConvertibleError> &InExpected )
    {
        LUMEN_EXPECT( Value, InExpected );
        return Value;
    }

    TExpected<Int32, FTargetError> PropagateAdlError ( const TExpected<Int32, FSourceError> &InExpected )
    {
        LUMEN_EXPECT( Value, InExpected );
        return Value;
    }

    TExpected<Int32, EExpectedTestError> TryExpectError ( const TExpected<Int32, EExpectedTestError> &InExpected,
                                                          Int32 &InOutCalls )
    {
        ++InOutCalls;
        LUMEN_TRY( InExpected );
        ++InOutCalls;
        return 21;
    }

    TExpected<void, EExpectedTestError> TryExpectVoid ( const TExpected<void, EExpectedTestError> &InExpected, Int32 &InOutCalls )
    {
        ++InOutCalls;
        LUMEN_TRY( InExpected );
        ++InOutCalls;
        return {};
    }

    TExpected<Int32, EExpectedTestError> ExpectAsError ( const TExpected<Int32, EExpectedTestError> &InExpected )
    {
        LUMEN_EXPECT_AS( Value, InExpected, EExpectedTestError::ErrorB );
        return Value;
    }

    struct FMoveOnlyValue
    {
        Int32 Value = 0;

        FMoveOnlyValue () = default;
        explicit FMoveOnlyValue ( const Int32 InValue ) noexcept : Value( InValue )
        {
            /* */
        }

        FMoveOnlyValue ( const FMoveOnlyValue & )           = delete;
        FMoveOnlyValue &operator=( const FMoveOnlyValue & ) = delete;
        FMoveOnlyValue ( FMoveOnlyValue && )                = default;
        FMoveOnlyValue &operator=( FMoveOnlyValue && )      = default;
    };

    TExpected<void, EExpectedTestError> AssignThroughExpectInto ( Int32 &OutValue,
                                                                  const TExpected<Int32, EExpectedTestError> &InExpected )
    {
        LUMEN_EXPECT_INTO( OutValue, InExpected );
        return {};
    }

    TExpected<void, EExpectedTestError> MoveThroughExpectInto ( FMoveOnlyValue &OutValue,
                                                                TExpected<FMoveOnlyValue, EExpectedTestError> &&InExpected )
    {
        LUMEN_EXPECT_INTO( OutValue, std::move( InExpected ) );
        return {};
    }

    TExpected<void, EExpectedTestError> AssignTwiceThroughExpectInto ( Int32 &OutValue,
                                                                       const TExpected<Int32, EExpectedTestError> &InFirst,
                                                                       const TExpected<Int32, EExpectedTestError> &InSecond )
    {
        LUMEN_EXPECT_INTO( OutValue, InFirst );
        LUMEN_EXPECT_INTO( OutValue, InSecond );
        return {};
    }

    TExpected<void, EExpectedTestError> AssignFromProducer ( Int32 &OutValue, Int32 &InOutCalls )
    {
        LUMEN_EXPECT_INTO( OutValue, ( [&InOutCalls] () -> TExpected<Int32, EExpectedTestError>
        {
            ++InOutCalls;
            return 21;
        } )() );
        return {};
    }

    TOptional<Int32> OptionalValue ( const TOptional<Int32> &InOptional )
    {
        LUMEN_OPTIONAL( Value, InOptional );
        return TOptional<Int32>( Value * 2 );
    }

    TExpected<Int32, EExpectedTestError> OptionalAsError ( const TOptional<Int32> &InOptional )
    {
        LUMEN_OPTIONAL_AS( Value, InOptional, EExpectedTestError::ErrorA );
        return Value;
    }

    TOptional<Int32> TryOptional ( const TOptional<Int32> &InOptional, Int32 &InOutCalls )
    {
        ++InOutCalls;
        LUMEN_TRY_OPTIONAL( InOptional );
        ++InOutCalls;
        return InOptional;
    }

    TExpected<Int32, EExpectedTestError> TryOptionalError ( const TOptional<EExpectedTestError> &InError, Int32 &InOutCalls )
    {
        ++InOutCalls;
        LUMEN_TRY_OPTIONAL_ERROR( InError );
        ++InOutCalls;
        return 42;
    }

    LUMEN_TEST( Expected_Constructor, ValueLValue )
    {
        constexpr Int32 SourceValue = 42;
        constexpr TExpected<Int32, EExpectedTestError> Exp( SourceValue );

        LUMEN_CHECK_TRUE( Exp.HasValue() );
        LUMEN_CHECK_EQ( *Exp, 42 );
    }

    LUMEN_TEST( Expected_Constructor, ValueRValue )
    {
        FString SourceText = "HelloLumen";
        const TExpected<FString, EExpectedTestError> Exp( std::move( SourceText ) );

        LUMEN_CHECK_TRUE( Exp.HasValue() );
        LUMEN_CHECK_EQ( *Exp, "HelloLumen" );
        // NOLINTNEXTLINE(bugprone-use-after-move,hicpp-invalid-access-moved,clang-analyzer-cplusplus.Move) — moved-from check
        LUMEN_CHECK_TRUE( SourceText.empty() );
    }

    LUMEN_TEST( Expected_Constructor, ErrorLValue )
    {
        constexpr EExpectedTestError SourceError = EExpectedTestError::ErrorA;
        constexpr TExpected<Int32, EExpectedTestError> Exp( FUnexpect{}, SourceError );

        LUMEN_CHECK_FALSE( Exp.HasValue() );
        LUMEN_CHECK_EQ( Exp.Error(), EExpectedTestError::ErrorA );
    }

    LUMEN_TEST( Expected_Constructor, ErrorRValue )
    {
        FString ErrorText = "CustomError";
        const TExpected<Int32, FString> Exp( FUnexpect{}, std::move( ErrorText ) );

        LUMEN_CHECK_FALSE( Exp.HasValue() );
        LUMEN_CHECK_EQ( Exp.Error(), "CustomError" );
        // NOLINTNEXTLINE(bugprone-use-after-move,hicpp-invalid-access-moved,clang-analyzer-cplusplus.Move) — moved-from check
        LUMEN_CHECK_TRUE( ErrorText.empty() );
    }

    LUMEN_TEST( Expected_Constructor, FromUnexpectedSameType )
    {
        constexpr TUnexpected<EExpectedTestError> Unexp( EExpectedTestError::ErrorB );
        constexpr TExpected<Int32, EExpectedTestError> Exp( Unexp );

        LUMEN_CHECK_FALSE( Exp.HasValue() );
        LUMEN_CHECK_EQ( Exp.Error(), EExpectedTestError::ErrorB );
    }

    LUMEN_TEST( MakeUnexpected, DeducedAndExplicitLValueCopy )
    {
        FString ErrorText = "LValueError";

        const TUnexpected<FString> DeducedUnexp  = MakeUnexpected( ErrorText );
        const TUnexpected<FString> ExplicitUnexp = MakeUnexpected<FString>( ErrorText );
        const FString ConstErrorText             = "ConstError";
        const TUnexpected<FString> ConstUnexp    = MakeUnexpected<FString>( ConstErrorText );

        static_assert( std::same_as<decltype( DeducedUnexp ), const TUnexpected<FString>> );
        LUMEN_CHECK_EQ( DeducedUnexp.Error(), "LValueError" );
        LUMEN_CHECK_EQ( ExplicitUnexp.Error(), "LValueError" );
        LUMEN_CHECK_EQ( ConstUnexp.Error(), "ConstError" );
        LUMEN_CHECK_EQ( ErrorText, "LValueError" );
        LUMEN_CHECK_EQ( ConstErrorText, "ConstError" );
    }

    LUMEN_TEST( MakeUnexpected, ExplicitRValueMoves )
    {
        FString ErrorText                = "MovedError";
        const TUnexpected<FString> Unexp = MakeUnexpected<FString>( std::move( ErrorText ) );

        LUMEN_CHECK_EQ( Unexp.Error(), "MovedError" );
        // NOLINTNEXTLINE(bugprone-use-after-move,hicpp-invalid-access-moved,clang-analyzer-cplusplus.Move) — moved-from check
        LUMEN_CHECK_TRUE( ErrorText.empty() );
    }

    LUMEN_TEST( MakeUnexpected, ExplicitBracedInitList )
    {
        const TUnexpected<FSourceError> Unexp = MakeUnexpected<FSourceError>( { .Code = 42 } );

        LUMEN_CHECK_EQ( Unexp.Error().Code, 42 );
    }

    LUMEN_TEST( Expected_Copy, Value )
    {
        constexpr TExpected<Int32, EExpectedTestError> Original( 42 );
        // NOLINTNEXTLINE(performance-unnecessary-copy-initialization) — copy under test
        constexpr TExpected<Int32, EExpectedTestError> Copy( Original );

        LUMEN_CHECK_TRUE( Copy.HasValue() );
        LUMEN_CHECK_EQ( *Copy, 42 );
    }

    LUMEN_TEST( Expected_Copy, Error )
    {
        constexpr TExpected<Int32, EExpectedTestError> Original( FUnexpect{}, EExpectedTestError::ErrorA );
        // NOLINTNEXTLINE(performance-unnecessary-copy-initialization) — copy under test
        constexpr TExpected<Int32, EExpectedTestError> Copy( Original );

        LUMEN_CHECK_FALSE( Copy.HasValue() );
        LUMEN_CHECK_EQ( Copy.Error(), EExpectedTestError::ErrorA );
    }

    LUMEN_TEST( Expected_Move, Value )
    {
        FString SourceText = "MoveValue";
        TExpected<FString, EExpectedTestError> Original( std::move( SourceText ) );

        TExpected<FString, EExpectedTestError> Moved( std::move( Original ) );

        LUMEN_CHECK_TRUE( Moved.HasValue() );
        LUMEN_CHECK_EQ( *Moved, "MoveValue" );
    }

    LUMEN_TEST( Expected_Move, Error )
    {
        FString ErrorText = "MoveError";
        TExpected<Int32, FString> Original( FUnexpect{}, std::move( ErrorText ) );

        TExpected<Int32, FString> Moved( std::move( Original ) );

        LUMEN_CHECK_FALSE( Moved.HasValue() );
        LUMEN_CHECK_EQ( Moved.Error(), "MoveError" );
    }

    LUMEN_TEST( Expected_CopyAssignment, ValueToValue )
    {
        const TExpected<Int32, EExpectedTestError> A( 10 );
        TExpected<Int32, EExpectedTestError> B( 20 );

        B = A;

        LUMEN_CHECK_TRUE( B.HasValue() );
        LUMEN_CHECK_EQ( *B, 10 );
    }

    LUMEN_TEST( Expected_CopyAssignment, ErrorToError )
    {
        const TExpected<Int32, EExpectedTestError> A( FUnexpect{}, EExpectedTestError::ErrorA );
        TExpected<Int32, EExpectedTestError> B( FUnexpect{}, EExpectedTestError::ErrorB );

        B = A;

        LUMEN_CHECK_FALSE( B.HasValue() );
        LUMEN_CHECK_EQ( B.Error(), EExpectedTestError::ErrorA );
    }

    LUMEN_TEST( Expected_CopyAssignment, ValueToError )
    {
        const TExpected<Int32, EExpectedTestError> A( 10 );
        TExpected<Int32, EExpectedTestError> B( FUnexpect{}, EExpectedTestError::ErrorA );

        B = A;

        LUMEN_CHECK_TRUE( B.HasValue() );
        LUMEN_CHECK_EQ( *B, 10 );
    }

    LUMEN_TEST( Expected_CopyAssignment, ErrorToValue )
    {
        const TExpected<Int32, EExpectedTestError> A( FUnexpect{}, EExpectedTestError::ErrorA );
        TExpected<Int32, EExpectedTestError> B( 10 );

        B = A;

        LUMEN_CHECK_FALSE( B.HasValue() );
        LUMEN_CHECK_EQ( B.Error(), EExpectedTestError::ErrorA );
    }

    LUMEN_TEST( Expected_CopyAssignment, SelfAssignment )
    {
        TExpected<Int32, EExpectedTestError> A( 42 );
        A = A;

        LUMEN_CHECK_TRUE( A.HasValue() );
        LUMEN_CHECK_EQ( *A, 42 );
    }

    LUMEN_TEST( Expected_MoveAssignment, ValueToValue )
    {
        TExpected<FString, EExpectedTestError> A( FString( "Moved" ) );
        TExpected<FString, EExpectedTestError> B( FString( "Old" ) );

        B = std::move( A );

        LUMEN_CHECK_TRUE( B.HasValue() );
        LUMEN_CHECK_EQ( *B, "Moved" );
    }

    LUMEN_TEST( Expected_MoveAssignment, ErrorToError )
    {
        TExpected<Int32, FString> A( FUnexpect{}, FString( "ErrA" ) );
        TExpected<Int32, FString> B( FUnexpect{}, FString( "ErrB" ) );

        B = std::move( A );

        LUMEN_CHECK_FALSE( B.HasValue() );
        LUMEN_CHECK_EQ( B.Error(), "ErrA" );
    }

    LUMEN_TEST( Expected_MoveAssignment, ValueToError )
    {
        TExpected<FString, EExpectedTestError> A( FString( "Moved" ) );
        TExpected<FString, EExpectedTestError> B( FUnexpect{}, EExpectedTestError::ErrorA );

        B = std::move( A );

        LUMEN_CHECK_TRUE( B.HasValue() );
        LUMEN_CHECK_EQ( *B, "Moved" );
    }

    LUMEN_TEST( Expected_MoveAssignment, ErrorToValue )
    {
        TExpected<Int32, FString> A( FUnexpect{}, FString( "ErrA" ) );
        TExpected<Int32, FString> B( 10 );

        B = std::move( A );

        LUMEN_CHECK_FALSE( B.HasValue() );
        LUMEN_CHECK_EQ( B.Error(), "ErrA" );
    }

    LUMEN_TEST( Expected_CopyAssignment, ThrowPreservesDestination )
    {
        FThrowingCopyState State;
        using FThrowingExpected = TExpected<FThrowingCopy, FThrowingCopy>;

        const FThrowingExpected ValueSource( FThrowingCopy( State, 42 ) );
        FThrowingExpected ErrorDestination( FUnexpect{}, FThrowingCopy( State, 7 ) );
        State.bThrow = true;

        Bool bCaught = false;
        try
        {
            ErrorDestination = ValueSource;
        }
        catch ( const FCopyFailure & )
        {
            bCaught = true;
        }

        LUMEN_CHECK_TRUE( bCaught );
        LUMEN_CHECK_FALSE( ErrorDestination.HasValue() );
        LUMEN_CHECK_EQ( ErrorDestination.Error().GetValue(), 7 );

        const FThrowingExpected ErrorSource( FUnexpect{}, FThrowingCopy( State, 9 ) );
        FThrowingExpected ValueDestination( FThrowingCopy( State, 11 ) );
        bCaught = false;
        try
        {
            ValueDestination = ErrorSource;
        }
        catch ( const FCopyFailure & )
        {
            bCaught = true;
        }

        LUMEN_CHECK_TRUE( bCaught );
        LUMEN_CHECK_TRUE( ValueDestination.HasValue() );
        LUMEN_CHECK_EQ( ValueDestination->GetValue(), 11 );

        State.bThrow     = false;
        ErrorDestination = ValueSource;
        LUMEN_CHECK_TRUE( ErrorDestination.HasValue() );
        LUMEN_CHECK_EQ( ErrorDestination->GetValue(), 42 );
    }

    LUMEN_TEST( Expected_ExpectMacro, LValueBindsWithoutCopy )
    {
        TExpected<FString, EExpectedTestError> Expected( FString( "value" ) );
        const auto Result = MutateThroughExpect( Expected );

        LUMEN_CHECK_TRUE( Result.HasValue() );
        LUMEN_CHECK_EQ( *Expected, "value-updated" );
    }

    LUMEN_TEST( Expected_Operators, ArrowSupportsRvalue )
    {
        TExpected<FString, EExpectedTestError> Expected( FString( "value" ) );
        LUMEN_CHECK_EQ( static_cast<Int32>( std::move( Expected )->size() ), 5 );
    }

    LUMEN_TEST( Expected_Operators, Dereference )
    {
        constexpr TExpected<Int32, EExpectedTestError> Exp( 42 );
        constexpr Int32 Value = *Exp;

        LUMEN_CHECK_EQ( Value, 42 );
    }

    LUMEN_TEST( Expected_Operators, Arrow )
    {
        TExpected<FString, EExpectedTestError> Exp( FString( "Arrow" ) );

        LUMEN_CHECK_EQ( static_cast<Int32>( Exp->size() ), 5 );
    }

    LUMEN_TEST( Expected_Operators, ErrorAccessor )
    {
        constexpr TExpected<Int32, EExpectedTestError> Exp( FUnexpect{}, EExpectedTestError::ErrorA );

        LUMEN_CHECK_EQ( Exp.Error(), EExpectedTestError::ErrorA );
    }

    LUMEN_TEST( Expected_Operators, ExplicitBool )
    {
        constexpr TExpected<Int32, EExpectedTestError> ExpValue( 42 );
        constexpr TExpected<Int32, EExpectedTestError> ExpError( FUnexpect{}, EExpectedTestError::ErrorA );

        LUMEN_CHECK_TRUE( static_cast<Bool>( ExpValue ) );
        LUMEN_CHECK_FALSE( static_cast<Bool>( ExpError ) );
    }

    LUMEN_TEST( Expected_Transform, Value )
    {
        constexpr TExpected<Int32, EExpectedTestError> Exp( 21 );

        constexpr auto Result = Exp.Transform( [] ( Int32 Value )
        {
            return Value * 2;
        } );

        LUMEN_CHECK_TRUE( Result.HasValue() );
        LUMEN_CHECK_EQ( *Result, 42 );
    }

    LUMEN_TEST( Expected_Transform, ErrorPropagates )
    {
        constexpr TExpected<Int32, EExpectedTestError> Exp( FUnexpect{}, EExpectedTestError::ErrorA );

        constexpr auto Result = Exp.Transform( [] ( Int32 Value )
        {
            return Value * 2;
        } );

        LUMEN_CHECK_FALSE( Result.HasValue() );
        LUMEN_CHECK_EQ( Result.Error(), EExpectedTestError::ErrorA );
    }

    LUMEN_TEST( Expected_Transform, TypeChange )
    {
        TExpected<Int32, EExpectedTestError> Exp( 42 );

        auto Result = Exp.Transform( [] ( Int32 Value )
        {
            return FString( std::to_string( Value ) );
        } );

        LUMEN_CHECK_TRUE( Result.HasValue() );
        LUMEN_CHECK_EQ( *Result, "42" );
    }

    LUMEN_TEST( Expected_AndThen, Value )
    {
        constexpr TExpected<Int32, EExpectedTestError> Exp( 21 );

        constexpr auto Result = Exp.AndThen( [] ( Int32 Value )
        {
            return TExpected<Int32, EExpectedTestError>( Value * 2 );
        } );

        LUMEN_CHECK_TRUE( Result.HasValue() );
        LUMEN_CHECK_EQ( *Result, 42 );
    }

    LUMEN_TEST( Expected_AndThen, InnerError )
    {
        constexpr TExpected<Int32, EExpectedTestError> Exp( 21 );

        constexpr auto Result = Exp.AndThen( [] ( Int32 )
        {
            return TExpected<Int32, EExpectedTestError>( FUnexpect{}, EExpectedTestError::ErrorA );
        } );

        LUMEN_CHECK_FALSE( Result.HasValue() );
        LUMEN_CHECK_EQ( Result.Error(), EExpectedTestError::ErrorA );
    }

    LUMEN_TEST( Expected_AndThen, ErrorPropagates )
    {
        constexpr TExpected<Int32, EExpectedTestError> Exp( FUnexpect{}, EExpectedTestError::ErrorA );

        constexpr auto Result = Exp.AndThen( [] ( Int32 Value )
        {
            return TExpected<Int32, EExpectedTestError>( Value * 2 );
        } );

        LUMEN_CHECK_FALSE( Result.HasValue() );
        LUMEN_CHECK_EQ( Result.Error(), EExpectedTestError::ErrorA );
    }

    LUMEN_TEST( Expected_AndThen, Chained )
    {
        constexpr TExpected<Int32, EExpectedTestError> Exp( 1 );

        constexpr auto Result = Exp.AndThen(
                                       [] ( Int32 V )
        {
            return TExpected<Int32, EExpectedTestError>( V + 1 );
        } )
                                    .AndThen( [] ( Int32 V )
        {
            return TExpected<Int32, EExpectedTestError>( V * 2 );
        } );

        LUMEN_CHECK_TRUE( Result.HasValue() );
        LUMEN_CHECK_EQ( *Result, 4 );
    }

    LUMEN_TEST( Expected_OrElse, ValueSkipsFunc )
    {
        TExpected<Int32, EExpectedTestError> Exp( 42 );

        auto Result = std::move( Exp ).OrElse( [] ( EExpectedTestError )
        {
            return TExpected<Int32, EExpectedTestError>( 0 );
        } );

        LUMEN_CHECK_TRUE( Result.HasValue() );
        LUMEN_CHECK_EQ( *Result, 42 );
    }

    LUMEN_TEST( Expected_OrElse, ErrorCallsFunc )
    {
        TExpected<Int32, EExpectedTestError> Exp( FUnexpect{}, EExpectedTestError::ErrorA );

        auto Result = std::move( Exp ).OrElse( [] ( EExpectedTestError )
        {
            return TExpected<Int32, EExpectedTestError>( 99 );
        } );

        LUMEN_CHECK_TRUE( Result.HasValue() );
        LUMEN_CHECK_EQ( *Result, 99 );
    }

    LUMEN_TEST( Expected_OrElse, ErrorPropagatesFromFunc )
    {
        TExpected<Int32, EExpectedTestError> Exp( FUnexpect{}, EExpectedTestError::ErrorA );

        auto Result = std::move( Exp ).OrElse( [] ( EExpectedTestError )
        {
            return TExpected<Int32, EExpectedTestError>( FUnexpect{}, EExpectedTestError::ErrorB );
        } );

        LUMEN_CHECK_FALSE( Result.HasValue() );
        LUMEN_CHECK_EQ( Result.Error(), EExpectedTestError::ErrorB );
    }

    LUMEN_TEST( Expected_Inspect, ValueCallsFunc )
    {
        TExpected<Int32, EExpectedTestError> Exp( 42 );
        Int32 Captured = 0;

        auto Result = std::move( Exp ).Inspect( [&] ( Int32 Value )
        {
            Captured = Value;
        } );

        LUMEN_CHECK_EQ( Captured, 42 );
        LUMEN_CHECK_TRUE( Result.HasValue() );
    }

    LUMEN_TEST( Expected_Inspect, ErrorSkipsFunc )
    {
        TExpected<Int32, EExpectedTestError> Exp( FUnexpect{}, EExpectedTestError::ErrorA );
        Int32 Captured = 0;

        auto Result = std::move( Exp ).Inspect( [&] ( Int32 Value )
        {
            Captured = Value;
        } );

        LUMEN_CHECK_EQ( Captured, 0 );
        LUMEN_CHECK_FALSE( Result.HasValue() );
    }

    LUMEN_TEST( Expected_ValueOr, ValueReturnsValue )
    {
        constexpr TExpected<Int32, EExpectedTestError> Exp( 42 );

        constexpr Int32 Result = Exp.ValueOr( 0 );

        LUMEN_CHECK_EQ( Result, 42 );
    }

    LUMEN_TEST( Expected_ValueOr, ErrorReturnsFallback )
    {
        constexpr TExpected<Int32, EExpectedTestError> Exp( FUnexpect{}, EExpectedTestError::ErrorA );

        constexpr Int32 Result = Exp.ValueOr( 99 );

        LUMEN_CHECK_EQ( Result, 99 );
    }

    LUMEN_TEST( Expected_Rebind, TypeAlias )
    {
        static_assert(
            Concepts::CSameAs<TExpected<Int32, EExpectedTestError>::Rebind<FString>, TExpected<FString, EExpectedTestError>> );
    }

    /**
     * TExpected<void, ErrorType> specialization tests
     */

    LUMEN_TEST( ExpectedVoid_Constructor, Default )
    {
        const TExpected<void, EExpectedTestError> Exp;

        LUMEN_CHECK_TRUE( Exp.HasValue() );
    }

    LUMEN_TEST( ExpectedVoid_Constructor, ErrorLValue )
    {
        constexpr TExpected<void, EExpectedTestError> Exp( FUnexpect{}, EExpectedTestError::ErrorA );

        LUMEN_CHECK_FALSE( Exp.HasValue() );
        LUMEN_CHECK_EQ( Exp.Error(), EExpectedTestError::ErrorA );
    }

    LUMEN_TEST( ExpectedVoid_Constructor, ErrorRValue )
    {
        FString ErrorText = "VoidError";
        const TExpected<void, FString> Exp( FUnexpect{}, std::move( ErrorText ) );

        LUMEN_CHECK_FALSE( Exp.HasValue() );
        LUMEN_CHECK_EQ( Exp.Error(), "VoidError" );
        // NOLINTNEXTLINE(bugprone-use-after-move,hicpp-invalid-access-moved,clang-analyzer-cplusplus.Move) — moved-from check
        LUMEN_CHECK_TRUE( ErrorText.empty() );
    }

    LUMEN_TEST( ExpectedVoid_Constructor, FromUnexpected )
    {
        constexpr TUnexpected<EExpectedTestError> Unexp( EExpectedTestError::ErrorB );
        constexpr TExpected<void, EExpectedTestError> Exp( Unexp );

        LUMEN_CHECK_FALSE( Exp.HasValue() );
        LUMEN_CHECK_EQ( Exp.Error(), EExpectedTestError::ErrorB );
    }

    LUMEN_TEST( ExpectedVoid_Copy, Value )
    {
        const TExpected<void, EExpectedTestError> Original;
        // NOLINTNEXTLINE(performance-unnecessary-copy-initialization) — copy under test
        const TExpected<void, EExpectedTestError> Copy( Original );

        LUMEN_CHECK_TRUE( Copy.HasValue() );
    }

    LUMEN_TEST( ExpectedVoid_Copy, Error )
    {
        constexpr TExpected<void, EExpectedTestError> Original( FUnexpect{}, EExpectedTestError::ErrorA );
        // NOLINTNEXTLINE(performance-unnecessary-copy-initialization) — copy under test
        constexpr TExpected<void, EExpectedTestError> Copy( Original );

        LUMEN_CHECK_FALSE( Copy.HasValue() );
        LUMEN_CHECK_EQ( Copy.Error(), EExpectedTestError::ErrorA );
    }

    LUMEN_TEST( ExpectedVoid_Move, Value )
    {
        TExpected<void, EExpectedTestError> Original;
        const TExpected<void, EExpectedTestError> Moved( std::move( Original ) );

        LUMEN_CHECK_TRUE( Moved.HasValue() );
    }

    LUMEN_TEST( ExpectedVoid_Move, Error )
    {
        TExpected<void, FString> Original( FUnexpect{}, FString( "VoidMoveError" ) );
        TExpected<void, FString> Moved( std::move( Original ) );

        LUMEN_CHECK_FALSE( Moved.HasValue() );
        LUMEN_CHECK_EQ( Moved.Error(), "VoidMoveError" );
    }

    LUMEN_TEST( ExpectedVoid_CopyAssignment, ValueToValue )
    {
        const TExpected<void, EExpectedTestError> A;
        TExpected<void, EExpectedTestError> B;

        B = A;

        LUMEN_CHECK_TRUE( B.HasValue() );
    }

    LUMEN_TEST( ExpectedVoid_CopyAssignment, ErrorToError )
    {
        const TExpected<void, EExpectedTestError> A( FUnexpect{}, EExpectedTestError::ErrorA );
        TExpected<void, EExpectedTestError> B( FUnexpect{}, EExpectedTestError::ErrorB );

        B = A;

        LUMEN_CHECK_FALSE( B.HasValue() );
        LUMEN_CHECK_EQ( B.Error(), EExpectedTestError::ErrorA );
    }

    LUMEN_TEST( ExpectedVoid_CopyAssignment, ValueToError )
    {
        const TExpected<void, EExpectedTestError> A;
        TExpected<void, EExpectedTestError> B( FUnexpect{}, EExpectedTestError::ErrorA );

        B = A;

        LUMEN_CHECK_TRUE( B.HasValue() );
    }

    LUMEN_TEST( ExpectedVoid_CopyAssignment, ErrorToValue )
    {
        const TExpected<void, EExpectedTestError> A( FUnexpect{}, EExpectedTestError::ErrorA );
        TExpected<void, EExpectedTestError> B;

        B = A;

        LUMEN_CHECK_FALSE( B.HasValue() );
        LUMEN_CHECK_EQ( B.Error(), EExpectedTestError::ErrorA );
    }

    LUMEN_TEST( ExpectedVoid_CopyAssignment, SelfAssignment )
    {
        TExpected<void, EExpectedTestError> A;
        A = A;

        LUMEN_CHECK_TRUE( A.HasValue() );
    }

    LUMEN_TEST( ExpectedVoid_MoveAssignment, ErrorToError )
    {
        TExpected<void, FString> A( FUnexpect{}, FString( "MovedErr" ) );
        TExpected<void, FString> B( FUnexpect{}, FString( "OldErr" ) );

        B = std::move( A );

        LUMEN_CHECK_FALSE( B.HasValue() );
        LUMEN_CHECK_EQ( B.Error(), "MovedErr" );
    }

    LUMEN_TEST( ExpectedVoid_MoveAssignment, ValueToError )
    {
        TExpected<void, EExpectedTestError> A;
        TExpected<void, EExpectedTestError> B( FUnexpect{}, EExpectedTestError::ErrorA );

        B = std::move( A );

        LUMEN_CHECK_TRUE( B.HasValue() );
    }

    LUMEN_TEST( ExpectedVoid_MoveAssignment, ErrorToValue )
    {
        TExpected<void, FString> A( FUnexpect{}, FString( "VoidErr" ) );
        TExpected<void, FString> B;

        B = std::move( A );

        LUMEN_CHECK_FALSE( B.HasValue() );
        LUMEN_CHECK_EQ( B.Error(), "VoidErr" );
    }

    LUMEN_TEST( ExpectedVoid_Operators, Dereference )
    {
        const TExpected<void, EExpectedTestError> Exp;

        *Exp;
    }

    LUMEN_TEST( ExpectedVoid_Operators, ErrorAccessor )
    {
        constexpr TExpected<void, EExpectedTestError> Exp( FUnexpect{}, EExpectedTestError::ErrorA );

        LUMEN_CHECK_EQ( Exp.Error(), EExpectedTestError::ErrorA );
    }

    LUMEN_TEST( ExpectedVoid_Operators, ExplicitBool )
    {
        const TExpected<void, EExpectedTestError> ExpValue;
        constexpr TExpected<void, EExpectedTestError> ExpError( FUnexpect{}, EExpectedTestError::ErrorA );

        LUMEN_CHECK_TRUE( static_cast<Bool>( ExpValue ) );
        LUMEN_CHECK_FALSE( static_cast<Bool>( ExpError ) );
    }

    LUMEN_TEST( ExpectedVoid_Rebind, TypeAlias )
    {
        static_assert(
            Concepts::CSameAs<TExpected<void, EExpectedTestError>::Rebind<Int32>, TExpected<Int32, EExpectedTestError>> );
    }

    /**
     * Result propagation macros
     */

    LUMEN_TEST( Expected_ExpectMacro, UnwrapsValue )
    {
        const TExpected<Int32, EExpectedTestError> Source( 21 );
        const auto Result = ExpectValue( Source );

        LUMEN_CHECK_HAS_VALUE( Result );
        LUMEN_CHECK_EQ( *Result, 22 );
    }

    LUMEN_TEST( Expected_ExpectMacro, PropagatesResultError )
    {
        const TExpected<Int32, EExpectedTestError> Source( FUnexpect{}, EExpectedTestError::ErrorB );
        const auto Result = ExpectValue( Source );

        LUMEN_CHECK_HAS_ERROR( Result );
        LUMEN_CHECK_EQ( Result.Error(), EExpectedTestError::ErrorB );
    }

    LUMEN_TEST( Expected_ExpectMacro, UnwrapsRValueValue )
    {
        TExpected<FString, EExpectedTestError> Source( FString( "MovedValue" ) );
        const auto Result = MoveThroughExpect( std::move( Source ) );

        LUMEN_CHECK_HAS_VALUE( Result );
        LUMEN_CHECK_EQ( *Result, "MovedValue" );
    }

    LUMEN_TEST( Expected_ExpectMacro, VoidResult )
    {
        const TExpected<void, EExpectedTestError> Success;
        const auto SuccessResult = ExpectVoid( Success );
        LUMEN_CHECK_HAS_VALUE( SuccessResult );

        const TExpected<void, EExpectedTestError> Failure( FUnexpect{}, EExpectedTestError::ErrorA );
        const auto FailureResult = ExpectVoid( Failure );
        LUMEN_CHECK_HAS_ERROR( FailureResult );
        LUMEN_CHECK_EQ( FailureResult.Error(), EExpectedTestError::ErrorA );
    }

    LUMEN_TEST( Expected_ExpectMacro, ConvertsErrorThroughFallback )
    {
        const TExpected<Int32, FConvertibleError> Source( FUnexpect{}, FConvertibleError{} );
        const auto Result = PropagateConvertibleError( Source );

        LUMEN_CHECK_HAS_ERROR( Result );
        LUMEN_CHECK_EQ( Result.Error(), 77 );
    }

    LUMEN_TEST( Expected_ExpectMacro, ConvertsErrorThroughAdl )
    {
        const TExpected<Int32, FSourceError> Source( FUnexpect{}, FSourceError{ 41 } );
        const auto Result = PropagateAdlError( Source );

        LUMEN_CHECK_HAS_ERROR( Result );
        LUMEN_CHECK_EQ( Result.Error().Code, 42 );
    }

    LUMEN_TEST( Expected_TryExpectErrorMacro, SuccessContinues )
    {
        Int32 Calls = 0;
        const TExpected<Int32, EExpectedTestError> Source( 21 );
        const auto Result = TryExpectError( Source, Calls );

        LUMEN_CHECK_HAS_VALUE( Result );
        LUMEN_CHECK_EQ( *Result, 21 );
        LUMEN_CHECK_EQ( Calls, 2 );
    }

    LUMEN_TEST( Expected_TryExpectErrorMacro, ErrorShortCircuits )
    {
        Int32 Calls = 0;
        const TExpected<Int32, EExpectedTestError> Source( FUnexpect{}, EExpectedTestError::ErrorA );
        const auto Result = TryExpectError( Source, Calls );

        LUMEN_CHECK_HAS_ERROR( Result );
        LUMEN_CHECK_EQ( Result.Error(), EExpectedTestError::ErrorA );
        LUMEN_CHECK_EQ( Calls, 1 );
    }

    LUMEN_TEST( Expected_TryExpectErrorMacro, VoidErrorShortCircuits )
    {
        Int32 Calls = 0;
        const TExpected<void, EExpectedTestError> Success;
        const auto SuccessResult = TryExpectVoid( Success, Calls );

        LUMEN_CHECK_HAS_VALUE( SuccessResult );
        LUMEN_CHECK_EQ( Calls, 2 );

        Calls = 0;
        const TExpected<void, EExpectedTestError> Failure( FUnexpect{}, EExpectedTestError::ErrorB );
        const auto FailureResult = TryExpectVoid( Failure, Calls );

        LUMEN_CHECK_HAS_ERROR( FailureResult );
        LUMEN_CHECK_EQ( FailureResult.Error(), EExpectedTestError::ErrorB );
        LUMEN_CHECK_EQ( Calls, 1 );
    }

    LUMEN_TEST( Expected_ExpectAsMacro, SuccessUnwrapsValue )
    {
        const TExpected<Int32, EExpectedTestError> Source( 21 );
        const auto Result = ExpectAsError( Source );

        LUMEN_CHECK_HAS_VALUE( Result );
        LUMEN_CHECK_EQ( *Result, 21 );
    }

    LUMEN_TEST( Expected_ExpectAsMacro, FailureUsesProvidedError )
    {
        const TExpected<Int32, EExpectedTestError> Source( FUnexpect{}, EExpectedTestError::ErrorA );
        const auto Result = ExpectAsError( Source );

        LUMEN_CHECK_HAS_ERROR( Result );
        LUMEN_CHECK_EQ( Result.Error(), EExpectedTestError::ErrorB );
    }

    LUMEN_TEST( Expected_ExpectIntoMacro, SuccessAssignsValue )
    {
        const TExpected<Int32, EExpectedTestError> Source( 21 );
        Int32 OutValue    = 0;
        const auto Result = AssignThroughExpectInto( OutValue, Source );

        LUMEN_CHECK_HAS_VALUE( Result );
        LUMEN_CHECK_EQ( OutValue, 21 );
    }

    LUMEN_TEST( Expected_ExpectIntoMacro, FailurePropagatesAndLeavesLvalueUntouched )
    {
        const TExpected<Int32, EExpectedTestError> Source( FUnexpect{}, EExpectedTestError::ErrorA );
        Int32 OutValue    = 7;
        const auto Result = AssignThroughExpectInto( OutValue, Source );

        LUMEN_CHECK_HAS_ERROR( Result );
        LUMEN_CHECK_EQ( Result.Error(), EExpectedTestError::ErrorA );
        LUMEN_CHECK_EQ( OutValue, 7 );
    }

    LUMEN_TEST( Expected_ExpectIntoMacro, MovesMoveOnlyValue )
    {
        FMoveOnlyValue OutValue{ 1 };
        const auto Result =
            MoveThroughExpectInto( OutValue, TExpected<FMoveOnlyValue, EExpectedTestError>( FMoveOnlyValue{ 42 } ) );

        LUMEN_CHECK_HAS_VALUE( Result );
        LUMEN_CHECK_EQ( OutValue.Value, 42 );
    }

    LUMEN_TEST( Expected_ExpectIntoMacro, IsRepeatable )
    {
        const TExpected<Int32, EExpectedTestError> First( 21 );
        const TExpected<Int32, EExpectedTestError> Second( 42 );
        const TExpected<Int32, EExpectedTestError> Failure( FUnexpect{}, EExpectedTestError::ErrorB );

        Int32 OutValue     = 0;
        const auto Success = AssignTwiceThroughExpectInto( OutValue, First, Second );
        LUMEN_CHECK_HAS_VALUE( Success );
        LUMEN_CHECK_EQ( OutValue, 42 );

        OutValue                  = 0;
        const auto ShortCircuited = AssignTwiceThroughExpectInto( OutValue, First, Failure );
        LUMEN_CHECK_HAS_ERROR( ShortCircuited );
        LUMEN_CHECK_EQ( ShortCircuited.Error(), EExpectedTestError::ErrorB );
        LUMEN_CHECK_EQ( OutValue, 21 );
    }

    LUMEN_TEST( Expected_ExpectIntoMacro, EvaluatesExpressionOnce )
    {
        Int32 OutValue    = 0;
        Int32 Calls       = 0;
        const auto Result = AssignFromProducer( OutValue, Calls );

        LUMEN_CHECK_HAS_VALUE( Result );
        LUMEN_CHECK_EQ( OutValue, 21 );
        LUMEN_CHECK_EQ( Calls, 1 );
    }

    LUMEN_TEST( ResultMacros_OptionalMacro, ExpectUnwrapsValue )
    {
        const TOptional<Int32> Source( 21 );
        const auto Result = OptionalValue( Source );

        LUMEN_CHECK_TRUE( Result.HasValue() );
        LUMEN_CHECK_EQ( *Result, 42 );
    }

    LUMEN_TEST( ResultMacros_OptionalMacro, ExpectAbsenceReturnsEmpty )
    {
        const TOptional<Int32> Source;
        const auto Result = OptionalValue( Source );

        LUMEN_CHECK_FALSE( Result.HasValue() );
    }

    LUMEN_TEST( ResultMacros_OptionalMacro, OptionalAsSuccessUnwrapsValue )
    {
        const TOptional<Int32> Source( 21 );
        const auto Result = OptionalAsError( Source );

        LUMEN_CHECK_HAS_VALUE( Result );
        LUMEN_CHECK_EQ( *Result, 21 );
    }

    LUMEN_TEST( ResultMacros_OptionalMacro, OptionalAsAbsenceBecomesError )
    {
        const TOptional<Int32> Source;
        const auto Result = OptionalAsError( Source );

        LUMEN_CHECK_HAS_ERROR( Result );
        LUMEN_CHECK_EQ( Result.Error(), EExpectedTestError::ErrorA );
    }

    LUMEN_TEST( ResultMacros_OptionalMacro, TryOptionalSuccessContinues )
    {
        Int32 Calls = 0;
        const TOptional<Int32> Source( 21 );
        const auto Result = TryOptional( Source, Calls );

        LUMEN_CHECK_TRUE( Result.HasValue() );
        LUMEN_CHECK_EQ( *Result, 21 );
        LUMEN_CHECK_EQ( Calls, 2 );
    }

    LUMEN_TEST( ResultMacros_OptionalMacro, TryOptionalAbsenceShortCircuits )
    {
        Int32 Calls = 0;
        const TOptional<Int32> Source;
        const auto Result = TryOptional( Source, Calls );

        LUMEN_CHECK_FALSE( Result.HasValue() );
        LUMEN_CHECK_EQ( Calls, 1 );
    }

    LUMEN_TEST( ResultMacros_OptionalMacro, TryOptionalErrorEmptyContinues )
    {
        Int32 Calls = 0;
        const TOptional<EExpectedTestError> Source;
        const auto Result = TryOptionalError( Source, Calls );

        LUMEN_CHECK_HAS_VALUE( Result );
        LUMEN_CHECK_EQ( *Result, 42 );
        LUMEN_CHECK_EQ( Calls, 2 );
    }

    LUMEN_TEST( ResultMacros_OptionalMacro, TryOptionalErrorHasValuePropagates )
    {
        Int32 Calls = 0;
        const TOptional<EExpectedTestError> Source( EExpectedTestError::ErrorB );
        const auto Result = TryOptionalError( Source, Calls );

        LUMEN_CHECK_HAS_ERROR( Result );
        LUMEN_CHECK_EQ( Result.Error(), EExpectedTestError::ErrorB );
        LUMEN_CHECK_EQ( Calls, 1 );
    }

    LUMEN_TEST( ResultMacros_Internal, MakeOptionalFailureUsesFactoryForOptional )
    {
        auto Failure                                      = Internal::MakeOptionalFailure( TOptional<Int32>(), [] ()
        {
            return EExpectedTestError::ErrorA;
        } );
        const TExpected<Int32, EExpectedTestError> Result = std::move( Failure );

        LUMEN_CHECK_HAS_ERROR( Result );
        LUMEN_CHECK_EQ( Result.Error(), EExpectedTestError::ErrorA );
    }

    LUMEN_TEST( ResultMacros_Internal, MakeOptionalFailureReusesResultError )
    {
        const TExpected<Int32, EExpectedTestError> Source( FUnexpect{}, EExpectedTestError::ErrorB );
        auto Failure                                      = Internal::MakeOptionalFailure( Source, [] ()
        {
            return EExpectedTestError::ErrorA;
        } );
        const TExpected<Int32, EExpectedTestError> Result = std::move( Failure );

        LUMEN_CHECK_HAS_ERROR( Result );
        LUMEN_CHECK_EQ( Result.Error(), EExpectedTestError::ErrorB );
    }

} // namespace

} // namespace Lumen
