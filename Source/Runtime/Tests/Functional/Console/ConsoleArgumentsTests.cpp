/**
 * @file ConsoleArgumentsTests.cpp
 * @brief Unit tests for the untyped half of console argument binding.
 */

#include <Console/ConsoleArguments.hpp>
#include <Tests/UnitTest.hpp>

namespace Lumen
{

LUMEN_TEST( ConsoleArguments_Document, NamesCollapseCasingsAndPositionalsFillTheRest )
{
    const TVector<FString> Tokens{ "size=1", "Box", "SIZE=2", "a b=c" };
    const TVector<FStringView> Fields{ "Name", "Size", "Label" };

    const Script::TScriptResult<Script::FValue> Document = Runtime::MakeConsoleArgumentDocument( Tokens, Fields );
    LUMEN_CHECK_HAS_VALUE( Document );
    LUMEN_CHECK_EQ( Document->Keys.size(), 3ULL );
    LUMEN_CHECK_TRUE( Document->Find( "Size" )->Text == "2" );
    LUMEN_CHECK_TRUE( Document->Find( "Name" )->Text == "Box" );
    LUMEN_CHECK_TRUE( Document->Find( "Label" )->Text == "a b=c" );
}

} // namespace Lumen
