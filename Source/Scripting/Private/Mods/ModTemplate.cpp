/**
 * @file ModTemplate.cpp
 * @brief Copying the mod template.
 */

#include <Mods/ModTemplate.hpp>

#include <Filesystem/File.hpp>

#include <Mods/ModDescriptorReader.hpp>

#include <Parser/Parser.hpp>

#include <Scripting/ModDescriptor.hpp>

#include <String/StringUtils.hpp>

#include <Templates/Vector.hpp>

#include <format>

/**
 * Private
 */

namespace
{

/** @brief What the files of the template write where the name of the mod goes. */
inline constexpr Lumen::FStringView NamePlaceholder = "@ModName@";

/* */

/**
 * @struct FTemplateEntries
 * @brief What a template holds, relative to its directory.
 */
struct FTemplateEntries final
{
    Lumen::TVector<Lumen::FString> Directories;
    Lumen::TVector<Lumen::FString> Files;
};

/* */

inline Lumen::TUnexpected<Lumen::Script::FScriptError> Unavailable ( const Lumen::Filesystem::FPath &InPath,
                                                                     const Lumen::FStringView InProblem ) noexcept
{
    return Lumen::Script::MakeScriptFailure( Lumen::Script::EScriptErrorCode::Unavailable,
                                             std::format( "'{}' {}.", InPath, InProblem ) );
}

/* */

Lumen::Script::TScriptResult<FTemplateEntries> ListTemplate ( Lumen::Filesystem::IFileSystem &InFileSystem,
                                                              const Lumen::Filesystem::FPath &InTemplate ) noexcept
{
    FTemplateEntries Entries;
    const Lumen::USize Prefix = ( InTemplate / "" ).ToString().size();
    const auto Listed         = InFileSystem.ForEachEntry(
        InTemplate, true, [&Entries, Prefix] ( const Lumen::Filesystem::FPath &InEntry, const Lumen::Bool bInDirectory )
    {
        ( bInDirectory ? Entries.Directories : Entries.Files ).push_back( InEntry.ToString().substr( Prefix ) );
        return true;
    } );
    if ( not Listed )
    {
        return Unavailable( InTemplate, "cannot be listed" );
    }
    return Entries;
}

/* */

Lumen::Script::TScriptResult<void> CopyEntries ( Lumen::Filesystem::IFileSystem &InFileSystem,
                                                 const FTemplateEntries &InEntries,
                                                 const Lumen::Filesystem::FPath &InTemplate,
                                                 const Lumen::Filesystem::FPath &InTarget,
                                                 const Lumen::FStringView InName ) noexcept
{
    if ( not InFileSystem.CreateDirectories( InTarget ) )
    {
        return Unavailable( InTarget, "cannot be created" );
    }
    for ( const Lumen::FString &Directory : InEntries.Directories )
    {
        if ( not InFileSystem.CreateDirectories( InTarget / Directory ) )
        {
            return Unavailable( InTarget / Directory, "cannot be created" );
        }
    }
    for ( const Lumen::FString &File : InEntries.Files )
    {
        const auto Text = Lumen::Filesystem::FFile::ReadAllText( InFileSystem, InTemplate / File );
        if ( not Text )
        {
            return Unavailable( InTemplate / File, "cannot be read" );
        }
        if ( not Lumen::Filesystem::FFile::WriteAllText( InFileSystem, InTarget / File,
                                                         Lumen::ReplaceAll( *Text, NamePlaceholder, InName ) ) )
        {
            return Unavailable( InTarget / File, "cannot be written" );
        }
    }
    return {};
}

} // namespace

/**
 * Public
 */

Lumen::Script::TScriptResult<void> Lumen::Scripting::CreateModFromTemplate ( Filesystem::IFileSystem &InFileSystem,
                                                                             const Filesystem::FPath &InTemplate,
                                                                             const Filesystem::FPath &InTarget,
                                                                             const FStringView InName,
                                                                             const FStringView InLanguage ) noexcept
{
    if ( InFileSystem.DirectoryExists( InTarget ) or InFileSystem.FileExists( InTarget ) )
    {
        return Script::MakeScriptFailure( Script::EScriptErrorCode::Collision, std::format( "'{}' already exists.", InTarget ) );
    }

    /** NOTE: Not ReadModDescriptor: the name in a template is the placeholder, which is not a valid mod name. */
    FModDescriptor Descriptor;
    if ( not InFileSystem.DirectoryExists( InTemplate ) or
         not Parser::FromFile( InFileSystem, InTemplate / ModDescriptorFile, Descriptor ) )
    {
        return Unavailable( InTemplate, "is missing or is not a mod template" );
    }
    if ( not InLanguage.empty() and not EqualsIgnoreCase( InLanguage, Descriptor.Language ) )
    {
        return Script::MakeScriptFailure(
            Script::EScriptErrorCode::Rejected,
            std::format( "the mod template is written for {}, not {}.", Descriptor.Language, InLanguage ) );
    }

    LUMEN_EXPECT( Entries, ListTemplate( InFileSystem, InTemplate ) );
    Script::TScriptResult<void> Copied = CopyEntries( InFileSystem, Entries, InTemplate, InTarget, InName );
    if ( not Copied )
    {
        static_cast<void>( InFileSystem.DeleteDirectory( InTarget, true ) );
    }
    return Copied;
}
