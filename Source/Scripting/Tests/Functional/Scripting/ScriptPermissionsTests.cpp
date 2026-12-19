/**
 * @file ScriptPermissionsTests.cpp
 * @brief Permission patterns: deny by default, wildcards, and the refusal message.
 */

#include <Scripting/ScriptPermissions.hpp>

#include <Tests/UnitTest.hpp>

namespace Lumen
{

namespace
{

    [[nodiscard]] Scripting::FScriptPermissions Allowing ( const FStringView InPattern, const FStringView InOther = {} )
    {
        Scripting::FScriptPermissions Permissions;
        Permissions.Allow.push_back( FString( InPattern ) );
        if ( not InOther.empty() )
        {
            Permissions.Allow.push_back( FString( InOther ) );
        }
        return Permissions;
    }

} // namespace

LUMEN_TEST( ScriptPermissions, NothingIsAllowedByDefault )
{
    const Scripting::FScriptPermissions Permissions;
    LUMEN_CHECK_FALSE( Permissions.IsAllowed( "World.Create" ) );
    LUMEN_CHECK_FALSE( Permissions.IsAllowed( "" ) );
}

LUMEN_TEST( ScriptPermissions, EverythingCanBeAllowedForTrustedContexts )
{
    const Scripting::FScriptPermissions Permissions = Scripting::FScriptPermissions::AllowEverything();
    LUMEN_CHECK_TRUE( Permissions.IsAllowed( "World.Create" ) );
    LUMEN_CHECK_TRUE( Permissions.IsAllowed( "Renderer.SetTechnique" ) );
}

LUMEN_TEST( ScriptPermissions, PatternsMatchWholeNamesWithWildcards )
{
    const Scripting::FScriptPermissions Permissions = Allowing( "World.*", "Renderer.Create*" );
    LUMEN_CHECK_TRUE( Permissions.IsAllowed( "World.Create" ) );
    LUMEN_CHECK_TRUE( Permissions.IsAllowed( "Renderer.CreatePrimitive" ) );
    LUMEN_CHECK_FALSE( Permissions.IsAllowed( "Renderer.SetTechnique" ) );
    LUMEN_CHECK_FALSE( Permissions.IsAllowed( "Input.KeyDown" ) );
    LUMEN_CHECK_FALSE( Permissions.IsAllowed( "NotWorld.Create" ) );
    LUMEN_CHECK_FALSE( Permissions.IsAllowed( "world.create" ) );
}

LUMEN_TEST( ScriptPermissions, ARefusalNamesTheFunctionTheGrantsAndAPatternThatWouldAllowIt )
{
    const Scripting::FScriptPermissions Permissions = Allowing( "Input.*" );

    LUMEN_CHECK_HAS_VALUE( Permissions.Require( "Input.KeyDown" ) );

    const Script::TScriptResult<void> Refused = Permissions.Require( "Renderer.SetTechnique" );
    LUMEN_CHECK_HAS_ERROR( Refused );
    LUMEN_CHECK_TRUE( Refused.Error().Code == Script::EScriptErrorCode::PermissionDenied );
    LUMEN_CHECK_TRUE( Refused.Error().Message.find( "Renderer.SetTechnique" ) != FString::npos );
    LUMEN_CHECK_TRUE( Refused.Error().Message.find( "Input.*" ) != FString::npos );
    LUMEN_CHECK_TRUE( Refused.Error().Message.find( "Renderer.*" ) != FString::npos );
}

LUMEN_TEST( ScriptPermissions, ARefusalWithNoGrantSaysSo )
{
    const Script::TScriptResult<void> Refused = Scripting::FScriptPermissions{}.Require( "World.Create" );
    LUMEN_CHECK_HAS_ERROR( Refused );
    LUMEN_CHECK_TRUE( Refused.Error().Message.find( "none" ) != FString::npos );
}

} // namespace Lumen
