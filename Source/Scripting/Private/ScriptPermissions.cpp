/**
 * @file ScriptPermissions.cpp
 * @brief Permission patterns.
 */

#include <Scripting/ScriptPermissions.hpp>

#include <Algo/Any.hpp>

#include <String/StringUtils.hpp>

#include <format>

/**
 * Public
 */

Lumen::Scripting::FScriptPermissions Lumen::Scripting::FScriptPermissions::AllowEverything () noexcept
{
    FScriptPermissions Permissions;
    Permissions.Allow.push_back( FString( "*" ) );
    return Permissions;
}

/* */

Lumen::Bool Lumen::Scripting::FScriptPermissions::IsAllowed ( const FStringView InQualifiedName ) const noexcept
{
    return Algo::AnyOf( Allow, [InQualifiedName] ( const FString &InPattern ) noexcept -> Bool
    {
        return MatchesWildcard( InPattern, InQualifiedName );
    } );
}

/* */

Lumen::Script::TScriptResult<void>
Lumen::Scripting::FScriptPermissions::Require ( const FStringView InQualifiedName ) const noexcept
{
    if ( IsAllowed( InQualifiedName ) ) [[likely]]
    {
        return {};
    }

    FString Granted;
    for ( const FString &Pattern : Allow )
    {
        Granted += Granted.empty() ? "" : ", ";
        Granted += Pattern;
    }

    const USize Dot             = InQualifiedName.find( '.' );
    const FStringView Namespace = Dot == FStringView::npos ? InQualifiedName : InQualifiedName.substr( 0U, Dot );
    const FString Suggestion    = Dot == FStringView::npos ? FString( InQualifiedName ) : std::format( "{}.*", Namespace );

    return MakeUnexpected( Script::FScriptError{
        .Code    = Script::EScriptErrorCode::PermissionDenied,
        .Message = std::format( "'{}' is not permitted: no granted pattern matches it (granted: {}); grant one such as '{}'",
                                InQualifiedName, Granted.empty() ? FString( "none" ) : Granted, Suggestion ),
    } );
}
