/**
 * @file ConsoleHandlesTests.cpp
 * @brief Functional tests for the table that names the objects a console line received.
 */

#include <Console/ConsoleHandles.hpp>

#include <Tests/UnitTest.hpp>

#include <Parser/ParserPath.hpp>
#include <Script/ScriptMarshal.hpp>
#include <Script/ScriptValue.hpp>
#include <Templates/Array.hpp>

namespace Lumen
{

namespace
{

    struct FProbe final
    {
        Int32 Value = 0;

        [[nodiscard]] Int32 GetValue () const noexcept
        {
            return Value;
        }
    };

} // namespace

namespace Script
{

    template <> struct TObjectTraits<FProbe>
    {
        static constexpr FStringView Name = "Probe";

        static constexpr TArray<FMethod, 1ULL> Methods{
            MakeMethod<Lumen::FProbe, &Lumen::FProbe::GetValue>( "GetValue" ),
        };
    };

} // namespace Script

namespace
{

    [[nodiscard]] Script::FValue MakeProbe ( const Int32 InValue )
    {
        return Script::MakeObjectValue( FProbe{ .Value = InValue } );
    }

    [[nodiscard]] Bool IsProbe ( const Script::FValue &InValue ) noexcept
    {
        return InValue.Kind == Parser::EValueKind::Opaque and InValue.Opaque->GetTypeName() == "Probe";
    }

} // namespace

LUMEN_TEST( FConsoleHandleTable_Stash, NamesATopLevelObjectAndRemembersIt )
{
    DevConsole::FConsoleHandleTable Table;
    Script::FValue Value = MakeProbe( 7 );

    const FString Name = Table.Stash( Value );
    LUMEN_CHECK_EQ( Name, "#1" );
    LUMEN_CHECK_EQ( Table.GetCount(), 1ULL );
    LUMEN_CHECK_TRUE( Value.Kind == Parser::EValueKind::String );
    LUMEN_CHECK_EQ( Value.Text, "#1" );
}

LUMEN_TEST( FConsoleHandleTable_Stash, ReplacesObjectsNestedInsideData )
{
    DevConsole::FConsoleHandleTable Table;
    Script::FValue Array = Script::FValue::MakeArray();
    Array.Items.push_back( MakeProbe( 1 ) );
    Array.Items.push_back( Script::FValue::MakeString( "plain" ) );
    Array.Items.push_back( MakeProbe( 2 ) );

    const FString Name = Table.Stash( Array );
    LUMEN_CHECK_TRUE( Name.empty() );
    LUMEN_CHECK_EQ( Table.GetCount(), 2ULL );
    LUMEN_CHECK_EQ( Array.Items[0].Text, "#1" );
    LUMEN_CHECK_EQ( Array.Items[1].Text, "plain" );
    LUMEN_CHECK_EQ( Array.Items[2].Text, "#2" );
}

LUMEN_TEST( FConsoleHandleTable_Resolve, TurnsANameBackIntoItsObject )
{
    DevConsole::FConsoleHandleTable Table;
    Script::FValue Stored = MakeProbe( 3 );
    static_cast<void>( Table.Stash( Stored ) );

    Script::FValue Payload = Script::FValue::MakeObject();
    static_cast<void>( Parser::AssignPath( Payload, "World", Script::FValue::MakeString( "#1" ) ) );
    static_cast<void>( Parser::AssignPath( Payload, "Label", Script::FValue::MakeString( "#9" ) ) );
    Table.Resolve( Payload );

    const Script::FValue *World = Parser::FindPath( Payload, "World" );
    LUMEN_CHECK_TRUE( World != nullptr );
    LUMEN_CHECK_TRUE( IsProbe( *World ) );

    const Script::FValue *Label = Parser::FindPath( Payload, "Label" );
    LUMEN_CHECK_TRUE( Label != nullptr );
    LUMEN_CHECK_EQ( Label->Text, "#9" );
}

LUMEN_TEST( FConsoleHandleTable_Release, ForgetsTheObjectAndNeverReusesItsName )
{
    DevConsole::FConsoleHandleTable Table;
    Script::FValue First    = MakeProbe( 1 );
    const FString FirstName = Table.Stash( First );

    LUMEN_CHECK_TRUE( Table.Release( FirstName ) );
    LUMEN_CHECK_FALSE( Table.Release( FirstName ) );
    LUMEN_CHECK_EQ( Table.GetCount(), 0ULL );

    Script::FValue Second    = MakeProbe( 2 );
    const FString SecondName = Table.Stash( Second );
    LUMEN_CHECK_TRUE( SecondName != FirstName );

    Script::FValue Stale = Script::FValue::MakeString( FirstName );
    Table.Resolve( Stale );
    LUMEN_CHECK_TRUE( Stale.Kind == Parser::EValueKind::String );
}

LUMEN_TEST( FConsoleHandleTable_Release, RefusesNamesThatAreNotHandles )
{
    DevConsole::FConsoleHandleTable Table;
    LUMEN_CHECK_FALSE( Table.Release( "" ) );
    LUMEN_CHECK_FALSE( Table.Release( "#" ) );
    LUMEN_CHECK_FALSE( Table.Release( "#x" ) );
    LUMEN_CHECK_FALSE( Table.Release( "#99" ) );
    LUMEN_CHECK_FALSE( Table.Release( "1" ) );
}

LUMEN_TEST( FConsoleHandleTable_ForEach, ListsEveryLiveHandleWithItsType )
{
    DevConsole::FConsoleHandleTable Table;
    Script::FValue First  = MakeProbe( 1 );
    Script::FValue Second = MakeProbe( 2 );
    static_cast<void>( Table.Stash( First ) );
    static_cast<void>( Table.Stash( Second ) );

    TVector<FString> Seen;
    Table.ForEach( [&Seen] ( const FString &InName, const FStringView InType )
    {
        Seen.push_back( InName + ":" + FString( InType ) );
    } );
    LUMEN_CHECK_EQ( Seen.size(), 2ULL );
    LUMEN_CHECK_EQ( Seen[0], "#1:Probe" );
    LUMEN_CHECK_EQ( Seen[1], "#2:Probe" );

    Table.Clear();
    LUMEN_CHECK_EQ( Table.GetCount(), 0ULL );
}

} // namespace Lumen
