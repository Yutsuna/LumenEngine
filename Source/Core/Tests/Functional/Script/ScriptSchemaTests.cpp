/**
 * @file ScriptSchemaTests.cpp
 * @brief Schema descriptions, and the bindings of durations, strong identifiers and taken values.
 */

#include <Script/ScriptSchema.hpp>
#include <Tests/UnitTest.hpp>

namespace Lumen
{

namespace
{

    enum class ESchemaColour : UInt8
    {
        Red,
        Green,
    };

    struct FSchemaId final
    {
        constexpr FSchemaId () noexcept = default;
        constexpr explicit FSchemaId ( const UInt64 InValue ) noexcept : Value( InValue )
        {
        }

        [[nodiscard]] constexpr UInt64 GetValue () const noexcept
        {
            return Value;
        }

    private:

        UInt64 Value = 0ULL;
    };

    struct FSchemaProbe final
    {
        Float32 Size         = 2.0F;
        ESchemaColour Colour = ESchemaColour::Green;
        TVector<FString> Names;
        TOptional<UInt32> Seed;
        TSharedPtr<int> Native;
        HAL::FDuration Delay{ 1500000000LL };
        FSchemaId Id;
    };

} // namespace

LUMEN_TEST( ScriptSchema, DescribesFieldsTypesDefaultsAndNativeOnly )
{
    const Script::FValue Schema  = Script::DescribeType<FSchemaProbe>();
    const Script::FValue *Fields = Schema.Find( "Fields" );
    LUMEN_CHECK_TRUE( Fields != nullptr );
    LUMEN_CHECK_EQ( Fields->Find( "Size" )->Find( "Default" )->Real, 2.0 );
    LUMEN_CHECK_TRUE( Fields->Find( "Colour" )->Find( "Default" )->Text == "Green" );
    LUMEN_CHECK_EQ( Fields->Find( "Colour" )->Find( "Values" )->Items.size(), 2ULL );
    LUMEN_CHECK_TRUE( Fields->Find( "Names" )->Find( "Element" )->Find( "Type" )->Text == "String" );
    LUMEN_CHECK_TRUE( Fields->Find( "Seed" )->Find( "Optional" )->bBoolean );
    LUMEN_CHECK_TRUE( Fields->Find( "Native" )->Find( "Type" )->Text == "native-only" );
    LUMEN_CHECK_EQ( Fields->Find( "Delay" )->Find( "Default" )->Real, 1.5 );
}

LUMEN_TEST( ScriptSchema, DurationsAreSecondsAndStrongIdsAreIntegers )
{
    Script::FCallArena Arena;
    const Script::TScriptResult<FSchemaProbe> Bound =
        Script::FromValue<FSchemaProbe>( Script::ParseLiteral( R"({"Delay":2.5,"Id":"42"})" ), Arena );
    LUMEN_CHECK_HAS_VALUE( Bound );
    LUMEN_CHECK_TRUE( Bound->Delay == HAL::FDuration{ 2500000000LL } );
    LUMEN_CHECK_EQ( Bound->Id.GetValue(), 42ULL );
    LUMEN_CHECK_EQ( Script::TakeValue( FSchemaId{ 7ULL } ).Magnitude, 7ULL );
}

} // namespace Lumen
