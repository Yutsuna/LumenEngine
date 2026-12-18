/**
 * @file ScriptLanguageCatalogTests.cpp
 * @brief The language registry: lookup, sharing, collisions and release.
 */

#include <ScriptLanguageCatalog.hpp>

#include <Tests/UnitTest.hpp>

#include "FakeLanguage.hpp"

namespace Lumen
{

namespace
{

    [[nodiscard]] Bool Mentions ( const Runtime::FRuntimeError &InError, const FStringView InText ) noexcept
    {
        return InError.Message.find( InText ) != FString::npos;
    }

} // namespace

LUMEN_TEST( ScriptLanguageCatalog, LanguagesAreFoundByNameAndByExtensionInAnyCase )
{
    Scripting::FScriptLanguageCatalog Catalog;
    Tests::FFakeLanguage Lua( "Lua", ".lua" );
    Tests::FFakeLanguage Wren( "Wren", ".wren" );
    LUMEN_CHECK_HAS_VALUE( Catalog.Register( Lua, "ScriptingLua" ) );
    LUMEN_CHECK_HAS_VALUE( Catalog.Register( Wren, "ScriptingWren" ) );

    LUMEN_CHECK_TRUE( Catalog.FindByName( "lua" ) == &Lua );
    LUMEN_CHECK_TRUE( Catalog.FindByName( "WREN" ) == &Wren );
    LUMEN_CHECK_TRUE( Catalog.FindByExtension( ".LUA" ) == &Lua );
    LUMEN_CHECK_TRUE( Catalog.FindByExtension( ".wren" ) == &Wren );
    LUMEN_CHECK_TRUE( Catalog.FindByName( "Python" ) == nullptr );
    LUMEN_CHECK_TRUE( Catalog.FindByExtension( ".py" ) == nullptr );

    const TVector<Scripting::IScriptLanguage *> Listed = Catalog.List();
    LUMEN_CHECK_EQ( Listed.size(), 2ULL );
    LUMEN_CHECK_TRUE( Listed[0] == &Lua );
    LUMEN_CHECK_TRUE( Listed[1] == &Wren );
}

LUMEN_TEST( ScriptLanguageCatalog, AnotherImplementationUnderATakenNameIsRefusedNamingTheHolder )
{
    Scripting::FScriptLanguageCatalog Catalog;
    Tests::FFakeLanguage First( "Lua", ".lua" );
    Tests::FFakeLanguage Rival( "lua", ".luau" );
    LUMEN_CHECK_HAS_VALUE( Catalog.Register( First, "ScriptingLua" ) );

    const auto Refused = Catalog.Register( Rival, "Other" );
    LUMEN_CHECK_HAS_ERROR( Refused );
    LUMEN_CHECK_TRUE( Mentions( Refused.Error(), "ScriptingLua" ) );
    LUMEN_CHECK_TRUE( Catalog.FindByName( "Lua" ) == &First );
    LUMEN_CHECK_TRUE( Catalog.FindByExtension( ".luau" ) == nullptr );
}

LUMEN_TEST( ScriptLanguageCatalog, AnExtensionAnotherLanguageHoldsIsRefusedNamingThatLanguage )
{
    Scripting::FScriptLanguageCatalog Catalog;
    Tests::FFakeLanguage First( "Lua", ".lua" );
    Tests::FFakeLanguage Clash( "Luau", ".LUA" );
    LUMEN_CHECK_HAS_VALUE( Catalog.Register( First, "ScriptingLua" ) );

    const auto Refused = Catalog.Register( Clash, "ScriptingLuau" );
    LUMEN_CHECK_HAS_ERROR( Refused );
    LUMEN_CHECK_TRUE( Mentions( Refused.Error(), ".LUA" ) );
    LUMEN_CHECK_TRUE( Mentions( Refused.Error(), "'Lua'" ) );
    LUMEN_CHECK_TRUE( Catalog.FindByName( "Luau" ) == nullptr );
}

LUMEN_TEST( ScriptLanguageCatalog, ExtensionsMustBeADotAndAName )
{
    Scripting::FScriptLanguageCatalog Catalog;
    Tests::FFakeLanguage NoDot( "A", "lua" );
    Tests::FFakeLanguage OnlyDot( "B", "." );
    Tests::FFakeLanguage Nameless( "", ".x" );
    LUMEN_CHECK_HAS_ERROR( Catalog.Register( NoDot, "Owner" ) );
    LUMEN_CHECK_HAS_ERROR( Catalog.Register( OnlyDot, "Owner" ) );
    LUMEN_CHECK_HAS_ERROR( Catalog.Register( Nameless, "Owner" ) );
    LUMEN_CHECK_TRUE( Catalog.List().empty() );
}

LUMEN_TEST( ScriptLanguageCatalog, ALanguageIsKeptWhileOneOwnerHoldsItAndDroppedAfterTheLast )
{
    Scripting::FScriptLanguageCatalog Catalog;
    Tests::FFakeLanguage Lua( "Lua", ".lua" );
    LUMEN_CHECK_HAS_VALUE( Catalog.Register( Lua, "A" ) );
    LUMEN_CHECK_HAS_VALUE( Catalog.Register( Lua, "B" ) );

    Catalog.ReleaseOwner( "A" );
    LUMEN_CHECK_TRUE( Catalog.FindByName( "Lua" ) == &Lua );

    Catalog.ReleaseOwner( "B" );
    LUMEN_CHECK_TRUE( Catalog.FindByName( "Lua" ) == nullptr );
    LUMEN_CHECK_TRUE( Catalog.FindByExtension( ".lua" ) == nullptr );

    /** NOTE: The name and the extension are free again. */
    Tests::FFakeLanguage Successor( "Lua", ".lua" );
    LUMEN_CHECK_HAS_VALUE( Catalog.Register( Successor, "C" ) );
}

} // namespace Lumen
