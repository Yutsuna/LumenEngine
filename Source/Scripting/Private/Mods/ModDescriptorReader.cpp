/**
 * @file ModDescriptorReader.cpp
 * @brief Reading and validating the `mod.toml` of a mod directory.
 */

#include <Mods/ModDescriptorReader.hpp>

#include <Algo/Any.hpp>

#include <Parser/Parser.hpp>

#include <String/StringUtils.hpp>

#include <format>

/**
 * Private
 */

namespace
{

Lumen::Bool IsNameCharacter ( const Lumen::AnsiChar InCharacter ) noexcept
{
    const Lumen::Bool bLetter = ( InCharacter >= 'a' and InCharacter <= 'z' ) or ( InCharacter >= 'A' and InCharacter <= 'Z' );
    const Lumen::Bool bDigit  = InCharacter >= '0' and InCharacter <= '9';
    return bLetter or bDigit or InCharacter == '_' or InCharacter == '-';
}

/** @brief An entry names a file of the mod directory: no separator, no parent reference. */
Lumen::Bool IsPlainFileName ( const Lumen::FStringView InName ) noexcept
{
    return not InName.empty() and InName.find_first_of( "/\\" ) == Lumen::FStringView::npos and
           InName.find( ".." ) == Lumen::FStringView::npos;
}

Lumen::TUnexpected<Lumen::Script::FScriptError> Invalid ( const Lumen::Script::EScriptErrorCode InCode,
                                                          Lumen::FString InMessage ) noexcept
{
    return Lumen::MakeUnexpected( Lumen::Script::FScriptError{ .Code = InCode, .Message = std::move( InMessage ) } );
}

} // namespace

/**
 * Public
 */

Lumen::Bool Lumen::Scripting::IsValidModName ( const FStringView InName ) noexcept
{
    if ( InName.empty() or InName.front() == '-' )
    {
        return false;
    }
    return not Algo::AnyOf( InName, [] ( const AnsiChar InCharacter ) noexcept
    {
        return not IsNameCharacter( InCharacter );
    } );
}

/* */

Lumen::FString Lumen::Scripting::MakeModModuleName ( const FStringView InModName )
{
    FString Name( ModModulePrefix );
    Name += InModName;
    return Name;
}

/* */

Lumen::Script::TScriptResult<Lumen::Scripting::FModDescriptor>
Lumen::Scripting::ReadModDescriptor ( Filesystem::IFileSystem &InFileSystem, const Filesystem::FPath &InDirectory ) noexcept
{
    const Filesystem::FPath File = InDirectory / ModDescriptorFile;
    if ( not InFileSystem.FileExists( File ) )
    {
        return Invalid( Script::EScriptErrorCode::UnknownName, std::format( "'{}' has no {}.", InDirectory, ModDescriptorFile ) );
    }

    FModDescriptor Descriptor;
    const Parser::TParseResult<void> Parsed = Parser::FromFile( InFileSystem, File, Descriptor );
    if ( not Parsed )
    {
        return Invalid( Script::EScriptErrorCode::InvalidArguments, std::format( "{}: {}", File, Parsed.Error().ToString() ) );
    }

    const auto Reject = [&File] ( const FStringView InProblem ) noexcept
    {
        return Invalid( Script::EScriptErrorCode::InvalidArguments, std::format( "{}: {}", File, InProblem ) );
    };

    if ( not IsValidModName( Descriptor.Name ) )
    {
        return Reject( std::format( "Name '{}' must be made of letters, digits, '_' and '-'.", Descriptor.Name ) );
    }
    if ( not EqualsIgnoreCase( Descriptor.Name, InDirectory.GetFilename() ) )
    {
        return Reject(
            std::format( "Name '{}' must be the name of its directory '{}'.", Descriptor.Name, InDirectory.GetFilename() ) );
    }
    if ( Descriptor.Language.empty() )
    {
        return Reject( "Language is empty." );
    }
    if ( not IsPlainFileName( Descriptor.Entry ) )
    {
        return Reject( std::format( "Entry '{}' must name a script of the mod directory.", Descriptor.Entry ) );
    }
    for ( const FString &Dependency : Descriptor.Dependencies )
    {
        if ( not IsValidModName( Dependency ) )
        {
            return Reject( std::format( "Dependency '{}' is not a mod name.", Dependency ) );
        }
    }
    for ( const FString &Capability : Descriptor.Capabilities )
    {
        if ( Capability.empty() )
        {
            return Reject( "A capability pattern is empty." );
        }
    }
    return Descriptor;
}
