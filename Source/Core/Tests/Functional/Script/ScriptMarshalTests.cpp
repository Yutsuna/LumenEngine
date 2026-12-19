/**
 * @file ScriptMarshalTests.cpp
 * @brief Unit tests for the script value model and marshaling.
 */

#include <Script/ScriptMarshal.hpp>

#include <Parser/ParserJSON.hpp>
#include <Templates/Array.hpp>
#include <Tests/UnitTest.hpp>

/**
 * Private
 */

namespace Lumen
{

namespace
{

    /** @brief A lease-like object: copies share the counter. */
    struct FTestCounter
    {
        TSharedPtr<Int32> Total;

        [[nodiscard]] Int32 Add ( const Int32 InAmount ) noexcept
        {
            *Total += InAmount;
            return *Total;
        }

        [[nodiscard]] Bool IsFree ( const Int32 InAmount, const Script::FValue &InOptions ) const noexcept
        {
            return InAmount == *Total and InOptions.Kind == Parser::EValueKind::Null;
        }

        [[nodiscard]] Script::TScriptResult<void> Fail () const noexcept
        {
            return MakeUnexpected( Script::FScriptError{ .Code = Script::EScriptErrorCode::Rejected, .Message = "no" } );
        }
    };

} // namespace

namespace Script
{

    template <> struct TObjectTraits<FTestCounter>
    {
        static constexpr FStringView Name = "Counter";

        static constexpr TArray<FMethod, 3U> Methods{
            MakeMethod<FTestCounter, &FTestCounter::Add>( "Add" ),
            MakeMethod<FTestCounter, &FTestCounter::Fail>( "Fail" ),
            MakeMethod<FTestCounter, &FTestCounter::IsFree>( "IsFree" ),
        };
    };

} // namespace Script

namespace
{

    using namespace Script;

    enum class ETestShape : UInt8
    {
        Box,
        Sphere,
    };

    struct FTestDesc
    {
        ETestShape Shape = ETestShape::Box;
        Maths::FVec3f Size{ 1.0F, 1.0F, 1.0F };
        FStringView Label;
        TSpan<const UInt32> Indices;
        FTestCounter Counter;
        TSharedPtr<ICallable> Callback;
        TSharedPtr<Int32> NativeOnly;
    };

    struct FRawCallable
    {
        ICallable *Callback = nullptr;
    };

    struct FRecursive
    {
        TVector<FRecursive> Children;
    };

    class FSumCallable final : public ICallable
    {
    public:

        [[nodiscard]] TScriptResult<FValue> Call ( const TSpan<const FValue> InArguments ) noexcept override
        {
            return ToValue( InArguments.size() );
        }
    };

    static_assert( CMarshalable<FTestDesc> );
    static_assert( CMarshalable<FRecursive> );
    static_assert( CMarshalable<Maths::FMat4x4f> );
    static_assert( not CMarshalable<FRawCallable> );
    static_assert( not CMarshalable<Int32 *> );

    [[nodiscard]] FValue MakeCounterValue () noexcept
    {
        return MakeObjectValue( FTestCounter{ .Total = MakeShared<Int32>( 0 ) } );
    }

    LUMEN_TEST( ScriptMarshal_Value, BindsAggregateWithViewsAndNestedObjects )
    {
        FValue Document = ParseLiteral( R"({"Shape":"sphere","Size":[1,2,3],"Label":"Ball","Indices":[4,5]})" );
        const TSharedRef<FSumCallable> Callable = MakeShared<FSumCallable>();
        const TSharedPtr<ICallable> Function    = Callable;
        Document.Append( "Counter", MakeCounterValue() );
        Document.Append( "Callback", ToValue( Function ) );

        FCallArena Arena;
        const TScriptResult<FTestDesc> Desc = FromValue<FTestDesc>( Document, Arena );
        Document                            = FValue::MakeNull();

        LUMEN_CHECK_HAS_VALUE( Desc );
        LUMEN_CHECK_TRUE( Desc->Shape == ETestShape::Sphere );
        LUMEN_CHECK_EQ( Desc->Size[2], 3.0F );
        LUMEN_CHECK_EQ( Desc->Label, "Ball" );
        LUMEN_CHECK_EQ( Desc->Indices.size(), 2U );
        LUMEN_CHECK_EQ( Desc->Indices[1], 5U );
        LUMEN_CHECK_TRUE( Desc->Counter.Total.IsValid() );
        LUMEN_CHECK_TRUE( Desc->Callback.Get() == Callable.Get() );
        LUMEN_CHECK_FALSE( Desc->NativeOnly.IsValid() );
    }

    LUMEN_TEST( ScriptMarshal_Value, RoundTripsAndKeepsNativeOnlyNull )
    {
        const TArray<UInt32, 2U> Indices{ 7U, 8U };
        const FTestDesc Source{
            .Shape      = ETestShape::Sphere,
            .Label      = "Ball",
            .Indices    = Indices,
            .Counter    = FTestCounter{ .Total = MakeShared<Int32>( 0 ) },
            .Callback   = {},
            .NativeOnly = MakeShared<Int32>( 1 ),
        };

        const FValue Document = ToValue( Source );
        const FString Json    = Parser::WriteJSON( Document, { .bPretty = false } );

        LUMEN_CHECK_EQ( Document.Find( "NativeOnly" )->Kind, Parser::EValueKind::Null );
        LUMEN_CHECK_EQ( Document.Find( "Counter" )->Kind, Parser::EValueKind::Opaque );
        LUMEN_CHECK_TRUE( Json.find( "<Counter>" ) != FString::npos );

        FCallArena Arena;
        const TScriptResult<FTestDesc> Back = FromValue<FTestDesc>( Document, Arena );
        LUMEN_CHECK_HAS_VALUE( Back );
        LUMEN_CHECK_EQ( Back->Indices.size(), 2U );
        LUMEN_CHECK_TRUE( Back->Counter.Total.Get() == Source.Counter.Total.Get() );
    }

    LUMEN_TEST( ScriptMarshal_Value, ReportsThePathOfTheOffendingValue )
    {
        FCallArena Arena;
        const auto Component = FromValue<FTestDesc>( ParseLiteral( R"({"Size":[1,"x",3]})" ), Arena );
        const auto Object    = FromValue<FTestDesc>( ParseLiteral( R"({"Counter":1})" ), Arena );
        const auto Native    = FromValue<FTestDesc>( ParseLiteral( R"({"NativeOnly":1})" ), Arena );

        LUMEN_CHECK_HAS_ERROR( Component );
        LUMEN_CHECK_TRUE( Component.Error().Code == EScriptErrorCode::TypeMismatch );
        LUMEN_CHECK_TRUE( Component.Error().Message.find( "Size[1]" ) != FString::npos );
        LUMEN_CHECK_HAS_ERROR( Object );
        LUMEN_CHECK_TRUE( Object.Error().Message.find( "expected Counter object" ) != FString::npos );
        LUMEN_CHECK_HAS_ERROR( Native );
    }

    LUMEN_TEST( ScriptMarshal_Method, InvokesThroughTheObjectType )
    {
        const TSharedPtr<FScriptObject> Object = FindObject( MakeCounterValue() );
        LUMEN_CHECK_TRUE( Object.IsValid() );
        LUMEN_CHECK_EQ( Object->GetType().Name, "Counter" );

        const FMethod &Add = Object->GetType().Methods[0];
        const TArray<FValue, 1U> Arguments{ ParseLiteral( "5" ) };
        const auto First  = Add.Invoke( Object->GetInstance(), Arguments );
        const auto Second = Add.Invoke( Object->GetInstance(), Arguments );
        LUMEN_CHECK_HAS_VALUE( First );
        LUMEN_CHECK_HAS_VALUE( Second );
        LUMEN_CHECK_EQ( Second->Magnitude, 10ULL );

        const auto Arity = Add.Invoke( Object->GetInstance(), {} );
        LUMEN_CHECK_HAS_ERROR( Arity );
        LUMEN_CHECK_TRUE( Arity.Error().Code == EScriptErrorCode::InvalidArguments );

        const TArray<FValue, 1U> Wrong{ ParseLiteral( "many" ) };
        const auto Typed = Add.Invoke( Object->GetInstance(), Wrong );
        LUMEN_CHECK_HAS_ERROR( Typed );
        LUMEN_CHECK_TRUE( Typed.Error().Message.find( "argument 1" ) != FString::npos );

        const auto Rejected = Object->GetType().Methods[1].Invoke( Object->GetInstance(), {} );
        LUMEN_CHECK_HAS_ERROR( Rejected );
        LUMEN_CHECK_TRUE( Rejected.Error().Code == EScriptErrorCode::Rejected );
    }

    LUMEN_TEST( ScriptMarshal_Method, TrailingFreeFormArgumentsMayBeLeftOut )
    {
        const TSharedPtr<FScriptObject> Object = FindObject( MakeCounterValue() );
        const FMethod &IsFree                  = Object->GetType().Methods[2];

        const TArray<FValue, 3U> Arguments{ ParseLiteral( "0" ), ParseLiteral( "{}" ), ParseLiteral( "1" ) };
        const TSpan<const FValue> Given{ Arguments };
        const auto Short = IsFree.Invoke( Object->GetInstance(), Given.first( 1ULL ) );
        const auto Full  = IsFree.Invoke( Object->GetInstance(), Given.first( 2ULL ) );
        LUMEN_CHECK_HAS_VALUE( Short );
        LUMEN_CHECK_TRUE( Short->bBoolean );
        LUMEN_CHECK_HAS_VALUE( Full );
        LUMEN_CHECK_FALSE( Full->bBoolean );

        const auto None = IsFree.Invoke( Object->GetInstance(), {} );
        const auto Many = IsFree.Invoke( Object->GetInstance(), Given );
        LUMEN_CHECK_HAS_ERROR( None );
        LUMEN_CHECK_TRUE( None.Error().Message.find( "1 to 2" ) != FString::npos );
        LUMEN_CHECK_HAS_ERROR( Many );
    }

    LUMEN_TEST( ScriptMarshal_Literal, ReadsJsonAndFallsBackToAString )
    {
        LUMEN_CHECK_EQ( ParseLiteral( "1.5" ).Kind, Parser::EValueKind::Float );
        LUMEN_CHECK_EQ( ParseLiteral( "true" ).Kind, Parser::EValueKind::Bool );
        LUMEN_CHECK_EQ( ParseLiteral( "[1,2]" ).Items.size(), 2U );
        LUMEN_CHECK_EQ( ParseLiteral( "Raster" ).Text, "Raster" );
        LUMEN_CHECK_EQ( ParseLiteral( "{broken" ).Kind, Parser::EValueKind::String );
        LUMEN_CHECK_FALSE( FindCallable( ParseLiteral( "1" ) ).IsValid() );
    }

    LUMEN_TEST( ScriptError_Failure, CarriesTheCodeAndTheMessage )
    {
        const TScriptResult<Int32> Failed = MakeScriptFailure( EScriptErrorCode::Collision, "already taken" );
        LUMEN_CHECK_FALSE( Failed.HasValue() );
        LUMEN_CHECK_TRUE( Failed.Error().Code == EScriptErrorCode::Collision );
        LUMEN_CHECK_EQ( Failed.Error().Message, "already taken" );
    }

} // namespace

} // namespace Lumen
