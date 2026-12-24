/**
 * @file DebugCustomStatsTests.cpp
 * @brief The numbers modules publish: accepted values, names, limits and release.
 */

#include <Debug/DebugCustomStats.hpp>

#include <Parser/ParserPath.hpp>
#include <Script/ScriptMarshal.hpp>
#include <Tests/UnitTest.hpp>

#include <format>
#include <limits>

namespace Lumen
{

namespace
{

    using FCustomStats = Runtime::Internal::FDebugCustomStats;

    /** @brief The number at a dotted name; empty when there is no such name, or no value. */
    [[nodiscard]] TOptional<Float64> ReadNumber ( FCustomStats &InStats, const FStringView InPath )
    {
        const Script::FValue Document     = InStats.MakeDocument();
        const Script::FValue *const Found = Parser::FindPath( Document, InPath );
        Float64 Number                    = 0.0;
        return Found != nullptr and Parser::Deserialize( *Found, Number ) ? TOptional<Float64>( Number ) : TOptional<Float64>{};
    }

    [[nodiscard]] Bool Exists ( FCustomStats &InStats, const FStringView InPath )
    {
        const Script::FValue Document = InStats.MakeDocument();
        return Parser::FindPath( Document, InPath ) != nullptr;
    }

} // namespace

LUMEN_TEST( DebugCustomStats, ANumberIsReadUnderTheNameOfItsOwner )
{
    FCustomStats Stats;
    LUMEN_CHECK_EQ( Stats.MakeDocument().Kind, Parser::EValueKind::Object );

    LUMEN_CHECK_HAS_VALUE( Stats.Set( "Mod.Boss", { .Name = "Enemies", .Value = Script::ToValue( 12 ) } ) );
    LUMEN_CHECK_HAS_VALUE( Stats.Set( "Mod.Boss", { .Name = "HealthPercent", .Value = Script::ToValue( -0.5 ) } ) );
    LUMEN_CHECK_HAS_VALUE( Stats.Set( "Game", { .Name = "Enemies", .Value = Script::ToValue( 3 ) } ) );
    LUMEN_CHECK_EQ( *ReadNumber( Stats, "Mod.Boss.Enemies" ), 12.0 );
    LUMEN_CHECK_EQ( *ReadNumber( Stats, "Mod.Boss.HealthPercent" ), -0.5 );
    LUMEN_CHECK_EQ( *ReadNumber( Stats, "Game.Enemies" ), 3.0 );

    /** An integer stays one: a count is not displayed with decimals. */
    const Script::FValue Document = Stats.MakeDocument();
    LUMEN_CHECK_EQ( Parser::FindPath( Document, "Mod.Boss.Enemies" )->Kind, Parser::EValueKind::Integer );

    LUMEN_CHECK_HAS_VALUE( Stats.Set( "Mod.Boss", { .Name = "Enemies", .Value = Script::ToValue( 11 ) } ) );
    LUMEN_CHECK_EQ( *ReadNumber( Stats, "Mod.Boss.Enemies" ), 11.0 );

    /** No value now: the name stays, as for the statistics of the engine. */
    LUMEN_CHECK_HAS_VALUE( Stats.Set( "Mod.Boss", { .Name = "Enemies", .Value = {} } ) );
    LUMEN_CHECK_TRUE( Exists( Stats, "Mod.Boss.Enemies" ) );
    LUMEN_CHECK_FALSE( ReadNumber( Stats, "Mod.Boss.Enemies" ).HasValue() );
}

LUMEN_TEST( DebugCustomStats, OnlyFiniteNumbersAndPlainNamesAreAccepted )
{
    FCustomStats Stats;
    for ( const FStringView Name : { "", "a.b", "a b", "a*", "../x" } )
    {
        LUMEN_CHECK_HAS_ERROR( Stats.Set( "Game", { .Name = FString( Name ), .Value = Script::ToValue( 1 ) } ) );
    }
    for ( const Script::FValue &Value :
          { Script::ToValue( std::numeric_limits<Float64>::quiet_NaN() ),
            Script::ToValue( std::numeric_limits<Float64>::infinity() ), Script::ToValue( true ),
            Script::ToValue( FString( "12" ) ), Script::FValue::MakeObject(), Script::FValue::MakeArray() } )
    {
        LUMEN_CHECK_HAS_ERROR( Stats.Set( "Game", { .Name = "Wrong", .Value = Value } ) );
    }
    LUMEN_CHECK_TRUE( Stats.MakeDocument().Keys.empty() );

    LUMEN_CHECK_HAS_VALUE( Stats.Set( "Game", { .Name = "Score", .Value = Script::ToValue( 1 ) } ) );
    const auto OtherCase = Stats.Set( "Game", { .Name = "score", .Value = Script::ToValue( 2 ) } );
    LUMEN_CHECK_HAS_ERROR( OtherCase );
    LUMEN_CHECK_TRUE( OtherCase.Error().Message.find( "Game.Score" ) != FString::npos );
    LUMEN_CHECK_EQ( *ReadNumber( Stats, "Game.Score" ), 1.0 );
}

LUMEN_TEST( DebugCustomStats, ANameNeverHidesTheStatisticsOfAnotherModule )
{
    FCustomStats Stats;
    LUMEN_CHECK_HAS_VALUE( Stats.Set( "Mod.Boss", { .Name = "Enemies", .Value = Script::ToValue( 1 ) } ) );
    LUMEN_CHECK_HAS_ERROR( Stats.Set( "Mod", { .Name = "Boss", .Value = Script::ToValue( 2 ) } ) );
    LUMEN_CHECK_EQ( *ReadNumber( Stats, "Mod.Boss.Enemies" ), 1.0 );

    LUMEN_CHECK_HAS_VALUE( Stats.Set( "Mod", { .Name = "Count", .Value = Script::ToValue( 2 ) } ) );
    LUMEN_CHECK_HAS_ERROR( Stats.Set( "Mod.Count", { .Name = "Enemies", .Value = Script::ToValue( 3 ) } ) );
    LUMEN_CHECK_EQ( *ReadNumber( Stats, "Mod.Count" ), 2.0 );
}

LUMEN_TEST( DebugCustomStats, AnOwnerLeavesWithItsNumbersOnly )
{
    FCustomStats Stats;
    LUMEN_CHECK_HAS_VALUE( Stats.Set( "Mod.Boss", { .Name = "Enemies", .Value = Script::ToValue( 1 ) } ) );
    LUMEN_CHECK_HAS_VALUE( Stats.Set( "Mod.Rain", { .Name = "Drops", .Value = Script::ToValue( 2 ) } ) );

    Stats.ReleaseOwner( "Mod" );
    LUMEN_CHECK_TRUE( Exists( Stats, "Mod.Boss.Enemies" ) );

    Stats.ReleaseOwner( "Mod.Boss" );
    LUMEN_CHECK_FALSE( Exists( Stats, "Mod.Boss" ) );
    LUMEN_CHECK_EQ( *ReadNumber( Stats, "Mod.Rain.Drops" ), 2.0 );
}

LUMEN_TEST( DebugCustomStats, AFullTableStillUpdatesWhatItHolds )
{
    FCustomStats Stats;
    for ( USize Index = 0ULL; Index < MaxDebugCustomStats; ++Index )
    {
        LUMEN_CHECK_HAS_VALUE(
            Stats.Set( "Game", { .Name = std::format( "Stat{}", Index ), .Value = Script::ToValue( Index ) } ) );
    }
    LUMEN_CHECK_HAS_ERROR( Stats.Set( "Mod.Boss", { .Name = "OneMore", .Value = Script::ToValue( 1 ) } ) );
    LUMEN_CHECK_HAS_VALUE( Stats.Set( "Game", { .Name = "Stat0", .Value = Script::ToValue( 7 ) } ) );
    LUMEN_CHECK_EQ( *ReadNumber( Stats, "Game.Stat0" ), 7.0 );

    Stats.ReleaseOwner( "Game" );
    LUMEN_CHECK_HAS_VALUE( Stats.Set( "Mod.Boss", { .Name = "OneMore", .Value = Script::ToValue( 1 ) } ) );
}

} // namespace Lumen
