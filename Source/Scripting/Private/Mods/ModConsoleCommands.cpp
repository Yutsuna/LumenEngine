/**
 * @file ModConsoleCommands.cpp
 * @brief The `mod.*` console commands.
 */

#include <Mods/ModConsoleCommands.hpp>

#include <Algo/ForEach.hpp>

#include <Meta/Reflection.hpp>

#include <String/StringUtils.hpp>

#include <format>

/**
 * Public
 */

Lumen::Scripting::FModConsoleCommands::FModConsoleCommands ( FModManager &InMods ) noexcept : Mods( InMods )
{
    /* */
}

/* */

Lumen::Runtime::TRuntimeResult<void>
Lumen::Scripting::FModConsoleCommands::Register ( Runtime::FConsoleRegistrar &InConsole ) noexcept
{
    LUMEN_TRY( InConsole.Command( "mod.list", "Lists the installed mods with their state and permissions.", this,
                                  &FModConsoleCommands::OnList ) );
    LUMEN_TRY( InConsole.Command( "mod.new", "Creates a mod from the template and loads it: mod.new <Name> [Language].", this,
                                  &FModConsoleCommands::OnNew ) );
    LUMEN_TRY(
        InConsole.Command( "mod.load", "Loads an installed mod that is not running.", this, &FModConsoleCommands::OnLoad ) );
    LUMEN_TRY( InConsole.Command( "mod.unload", "Unloads a mod, and the mods that depend on it.", this,
                                  &FModConsoleCommands::OnUnload ) );
    LUMEN_TRY( InConsole.Command( "mod.reload", "Reloads a mod from its files, and the mods that depend on it.", this,
                                  &FModConsoleCommands::OnReload ) );
    LUMEN_TRY( InConsole.Command( "mod.open", "Prints the directory of a mod.", this, &FModConsoleCommands::OnOpen ) );
    LUMEN_TRY( InConsole.Command( "mod.attach", "Runs the script typed in the console inside a running mod.", this,
                                  &FModConsoleCommands::OnAttach ) );
    LUMEN_TRY( InConsole.Command( "mod.detach", "Runs the script typed in the console in the console's own context again.", this,
                                  &FModConsoleCommands::OnDetach ) );
    LUMEN_TRY( InConsole.Command( "mod.grant",
                                  "Lets a mod use more of the API until the engine stops: mod.grant <Name> <Pattern>.", this,
                                  &FModConsoleCommands::OnGrant ) );
    return {};
}

/**
 * Private
 */

Lumen::Script::TScriptResult<Lumen::FString>
Lumen::Scripting::FModConsoleCommands::OnList ( const Runtime::FConsoleNoArguments & /** InArguments */ ) noexcept
{
    const FModCatalog &Catalog = Mods.GetCatalog();
    if ( Catalog.GetMods().empty() and Catalog.GetIssues().empty() )
    {
        return FString( "no mod is installed: mod.new <Name> creates one" );
    }

    FString Text;
    Algo::ForEach( Catalog.GetMods(), [&Text] ( const FModEntry &InMod ) noexcept
    {
        AppendLine( Text, std::format( "{}  {}  {}  {}", InMod.Descriptor.Name, InMod.Descriptor.Version,
                                       InMod.Descriptor.Language, Meta::EnumName( InMod.State ) ) );
        if ( not InMod.Problem.empty() )
        {
            AppendLine( Text, std::format( "  ! {}", InMod.Problem ) );
        }

        FString Permissions = JoinStrings( InMod.Descriptor.Capabilities, " " );
        Algo::ForEach( InMod.SessionGrants, [&Permissions] ( const FString &InPattern ) noexcept
        {
            AppendSeparated( Permissions, InPattern, " " );
        } );
        AppendLine( Text, std::format( "  may use: {}", Permissions.empty() ? "nothing" : Permissions ) );
    } );
    Algo::ForEach( Catalog.GetIssues(), [&Text] ( const FModDiscoveryIssue &InIssue ) noexcept
    {
        AppendLine( Text, std::format( "unusable  {}  ! {}", InIssue.Directory, InIssue.Message ) );
    } );
    return Text;
}

/* */

Lumen::Script::TScriptResult<Lumen::FString>
Lumen::Scripting::FModConsoleCommands::OnNew ( const FModNewArguments &InArguments ) noexcept
{
    return Mods.New( InArguments.Name, InArguments.Language );
}

/* */

Lumen::Script::TScriptResult<Lumen::FString>
Lumen::Scripting::FModConsoleCommands::OnLoad ( const FModNameArguments &InArguments ) noexcept
{
    return Mods.Load( InArguments.Name );
}

/* */

Lumen::Script::TScriptResult<Lumen::FString>
Lumen::Scripting::FModConsoleCommands::OnUnload ( const FModNameArguments &InArguments ) noexcept
{
    return Mods.Unload( InArguments.Name );
}

/* */

Lumen::Script::TScriptResult<Lumen::FString>
Lumen::Scripting::FModConsoleCommands::OnReload ( const FModNameArguments &InArguments ) noexcept
{
    return Mods.Reload( InArguments.Name );
}

/* */

Lumen::Script::TScriptResult<Lumen::FString>
Lumen::Scripting::FModConsoleCommands::OnOpen ( const FModNameArguments &InArguments ) noexcept
{
    LUMEN_EXPECT( Mod, Mods.GetCatalog().Require( InArguments.Name ) );
    return Mod->Directory.ToString();
}

/* */

Lumen::Script::TScriptResult<Lumen::FString>
Lumen::Scripting::FModConsoleCommands::OnAttach ( const FModNameArguments &InArguments ) noexcept
{
    return Mods.GetAttachment().Attach( InArguments.Name );
}

/* */

Lumen::Script::TScriptResult<Lumen::FString>
Lumen::Scripting::FModConsoleCommands::OnDetach ( const Runtime::FConsoleNoArguments & /** InArguments */ ) noexcept
{
    return Mods.GetAttachment().Detach();
}

/* */

Lumen::Script::TScriptResult<Lumen::FString>
Lumen::Scripting::FModConsoleCommands::OnGrant ( const FModGrantArguments &InArguments ) noexcept
{
    return Mods.Grant( InArguments.Name, InArguments.Pattern );
}
