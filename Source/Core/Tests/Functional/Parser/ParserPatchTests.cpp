/**
 * @file ParserPatchTests.cpp
 * @brief Partial values: what a patch changes, what it keeps and what it refuses.
 */

#include <Parser/ParserPatch.hpp>
#include <Tests/UnitTest.hpp>

#include <Script/ScriptMarshal.hpp>
#include <Script/ScriptSchema.hpp>
#include <Script/ScriptValue.hpp>

#include <Templates/Optional.hpp>
#include <Templates/Vector.hpp>

namespace Lumen
{

#if LUMEN_HAS_REFLECTION

namespace
{

    enum class EPatchQuality : UInt8
    {
        Low,
        High,
    };

    struct FPatchFilter final
    {
        UInt32 PassCount = 4U;
        Float32 Strength = 1.0F;

        friend Bool operator==( const FPatchFilter &, const FPatchFilter & ) = default;
    };

    struct FPatchSettings final
    {
        Float32 Scale         = 1.0F;
        EPatchQuality Quality = EPatchQuality::Low;
        FPatchFilter Filter{};
        TVector<UInt32> Levels = { 1U, 2U };
        TOptional<UInt32> Seed;
    };

    using FSettingsPatch = Parser::TPatch<FPatchSettings>;

    /** @brief What a script or the console hands over: a document read into a patch. */
    Script::TScriptResult<FSettingsPatch> ReadPatch ( const FStringView InText )
    {
        Script::FCallArena Arena;
        return Script::FromValue<FSettingsPatch>( Script::ParseLiteral( InText ), Arena );
    }

    /** @brief Settings where nothing holds its default, so that a reset field shows. */
    FPatchSettings MakeChangedSettings ()
    {
        return { .Scale   = 0.5F,
                 .Quality = EPatchQuality::High,
                 .Filter  = { .PassCount = 2U, .Strength = 3.0F },
                 .Levels  = { 7U },
                 .Seed    = TOptional<UInt32>{ 9U } };
    }

    Bool AreSame ( const FPatchSettings &InSettingsA, const FPatchSettings &InSettingsB )
    {
        return InSettingsA.Scale == InSettingsB.Scale and InSettingsA.Quality == InSettingsB.Quality and
               InSettingsA.Filter == InSettingsB.Filter and InSettingsA.Levels == InSettingsB.Levels and
               InSettingsA.Seed.ValueOr( 0U ) == InSettingsB.Seed.ValueOr( 0U );
    }

} // namespace

LUMEN_TEST( ParserPatch, ChangesOnlyTheNamedFields )
{
    const auto Patch = ReadPatch( R"({"filter":{"PassCount":6}})" );
    LUMEN_CHECK_HAS_VALUE( Patch );

    const Parser::TParseResult<FPatchSettings> Patched = Patch->ApplyTo( MakeChangedSettings() );
    LUMEN_CHECK_HAS_VALUE( Patched );

    FPatchSettings Expected   = MakeChangedSettings();
    Expected.Filter.PassCount = 6U;
    LUMEN_CHECK_TRUE( AreSame( *Patched, Expected ) );
}

LUMEN_TEST( ParserPatch, AnEmptyPatchChangesNothing )
{
    for ( const FStringView Text : { FStringView{ "{}" }, FStringView{ "null" }, FStringView{ R"({"Filter":{}})" } } )
    {
        const auto Patch = ReadPatch( Text );
        LUMEN_CHECK_HAS_VALUE( Patch );
        LUMEN_CHECK_TRUE( AreSame( *Patch->ApplyTo( MakeChangedSettings() ), MakeChangedSettings() ) );
    }
    LUMEN_CHECK_TRUE( AreSame( *FSettingsPatch{}.ApplyTo( MakeChangedSettings() ), MakeChangedSettings() ) );
}

LUMEN_TEST( ParserPatch, ArraysAndOptionalsAreReplacedAsAWhole )
{
    const auto Patch = ReadPatch( R"({"Levels":[3,4,5],"Seed":null})" );
    LUMEN_CHECK_HAS_VALUE( Patch );

    const Parser::TParseResult<FPatchSettings> Patched = Patch->ApplyTo( MakeChangedSettings() );
    LUMEN_CHECK_HAS_VALUE( Patched );
    LUMEN_CHECK_EQ( Patched->Levels.size(), 3ULL );
    LUMEN_CHECK_EQ( Patched->Levels.front(), 3U );
    LUMEN_CHECK_FALSE( Patched->Seed.HasValue() );
    LUMEN_CHECK_EQ( Patched->Scale, 0.5F );
}

LUMEN_TEST( ParserPatch, ATypoOrAWrongTypeFailsWhenThePatchIsRead )
{
    const auto Unknown = ReadPatch( R"({"Filter":{"PasCount":6}})" );
    LUMEN_CHECK_HAS_ERROR( Unknown );
    LUMEN_CHECK_TRUE( Unknown.Error().Message.find( "Filter.PasCount" ) != FString::npos );

    LUMEN_CHECK_HAS_ERROR( ReadPatch( R"({"Scale":true})" ) );
    LUMEN_CHECK_HAS_ERROR( ReadPatch( R"({"Quality":"Medium"})" ) );
    LUMEN_CHECK_HAS_ERROR( ReadPatch( R"([1,2])" ) );
}

LUMEN_TEST( ParserPatch, TextValuesOfTheConsoleAreConverted )
{
    const auto Patch = ReadPatch( R"({"Scale":"0.25","Quality":"high","Filter":{"PassCount":"8"}})" );
    LUMEN_CHECK_HAS_VALUE( Patch );

    const Parser::TParseResult<FPatchSettings> Patched = Patch->ApplyTo( FPatchSettings{} );
    LUMEN_CHECK_HAS_VALUE( Patched );
    LUMEN_CHECK_EQ( Patched->Scale, 0.25F );
    LUMEN_CHECK_TRUE( Patched->Quality == EPatchQuality::High );
    LUMEN_CHECK_EQ( Patched->Filter.PassCount, 8U );
}

LUMEN_TEST( ParserPatch, FromSetsEveryField )
{
    const Parser::TParseResult<FPatchSettings> Patched = FSettingsPatch::From( MakeChangedSettings() ).ApplyTo( {} );
    LUMEN_CHECK_HAS_VALUE( Patched );
    LUMEN_CHECK_TRUE( AreSame( *Patched, MakeChangedSettings() ) );
}

LUMEN_TEST( ParserPatch, ItsWrittenFormNamesOnlyWhatItChanges )
{
    const auto Patch = ReadPatch( R"({"Filter":{"PassCount":6}})" );
    LUMEN_CHECK_HAS_VALUE( Patch );

    const Script::FValue Written = Script::ToValue( *Patch );
    LUMEN_CHECK_EQ( Written.Keys.size(), 1ULL );
    LUMEN_CHECK_EQ( Written.Find( "Filter" )->Keys.size(), 1ULL );
    LUMEN_CHECK_EQ( Written.Find( "Filter" )->Find( "PassCount" )->Magnitude, 6ULL );
}

LUMEN_TEST( ParserPatch, TheSchemaDescribesThePatchedTypeWithOptionalFields )
{
    const Script::FValue Schema  = Script::DescribeType<FSettingsPatch>();
    const Script::FValue *Fields = Schema.Find( "Fields" );
    LUMEN_CHECK_TRUE( Fields != nullptr );
    LUMEN_CHECK_TRUE( Schema.Find( "Type" )->Text == "FPatchSettings" );
    LUMEN_CHECK_TRUE( Fields->Find( "Scale" )->Find( "Optional" )->bBoolean );
    LUMEN_CHECK_EQ( Fields->Find( "Scale" )->Find( "Default" )->Real, 1.0 );
    LUMEN_CHECK_EQ( Fields->Find( "Quality" )->Find( "Values" )->Items.size(), 2ULL );

    const Script::FValue *PassCount = Fields->Find( "Filter" )->Find( "Fields" )->Find( "PassCount" );
    LUMEN_CHECK_TRUE( PassCount->Find( "Optional" )->bBoolean );
    LUMEN_CHECK_EQ( PassCount->Find( "Default" )->Magnitude, 4ULL );

    /** NOTE: The type itself still describes plain fields. */
    LUMEN_CHECK_FALSE( Script::DescribeType<FPatchSettings>().Find( "Fields" )->Find( "Scale" )->HasKey( "Optional" ) );
}

#endif

} // namespace Lumen
