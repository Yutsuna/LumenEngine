/**
 * @file ModConsoleCommands.cpp
 * @brief The `mod.*` console commands.
 */

#include <Mods/ModConsoleCommands.hpp>

#include <Meta/Reflection.hpp>

#include <String/StringUtils.hpp>

#include <format>

/**
 * Private
 */

namespace
{

/** @brief Every command that acts on one mod needs its name. */
Lumen::Script::TScriptResult<Lumen::FStringView> RequireName ( const Lumen::FString &InName ) noexcept
{
    if ( InName.empty() )
    {
        return Lumen::MakeUnexpected( Lumen::Script::FScriptError{ .Code    = Lumen::Script::EScriptErrorCode::InvalidArguments,
                                                                   .Message = "a mod name is needed: mod.list shows them." } );
    }
    return Lumen::FStringView( InName );
}

} // namespace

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
    const TVector<FModSummary> Summaries = Mods.List();
    if ( Summaries.empty() and Mods.GetIssues().empty() )
    {
        return FString( "no mod is installed: mod.new <Name> creates one" );
    }

    FString Text;
    for ( const FModSummary &Summary : Summaries )
    {
        AppendLine( Text, std::format( "{}  {}  {}  {}", Summary.Name, Summary.Version, Summary.Language,
                                       Meta::EnumName( Summary.State ) ) );
        if ( not Summary.Problem.empty() )
        {
            AppendLine( Text, std::format( "  ! {}", Summary.Problem ) );
        }

        FString Allowed;
        for ( const FString &Pattern : Summary.Capabilities )
        {
            Allowed += Allowed.empty() ? "" : " ";
            Allowed += Pattern;
        }
        AppendLine( Text, std::format( "  may use: {}", Allowed.empty() ? FString( "nothing" ) : Allowed ) );
    }
    for ( const FModDiscoveryIssue &Issue : Mods.GetIssues() )
    {
        AppendLine( Text, std::format( "unusable  {}  ! {}", Issue.Directory, Issue.Message ) );
    }
    return Text;
}

/* */

Lumen::Script::TScriptResult<Lumen::FString>
Lumen::Scripting::FModConsoleCommands::OnNew ( const FModNewArguments &InArguments ) noexcept
{
    LUMEN_EXPECT( Name, RequireName( InArguments.Name ) );
    return Mods.New( Name, InArguments.Language );
}

/* */

Lumen::Script::TScriptResult<Lumen::FString>
Lumen::Scripting::FModConsoleCommands::OnLoad ( const FModNameArguments &InArguments ) noexcept
{
    LUMEN_EXPECT( Name, RequireName( InArguments.Name ) );
    return Mods.Load( Name );
}

/* */

Lumen::Script::TScriptResult<Lumen::FString>
Lumen::Scripting::FModConsoleCommands::OnUnload ( const FModNameArguments &InArguments ) noexcept
{
    LUMEN_EXPECT( Name, RequireName( InArguments.Name ) );
    return Mods.Unload( Name );
}

/* */

Lumen::Script::TScriptResult<Lumen::FString>
Lumen::Scripting::FModConsoleCommands::OnReload ( const FModNameArguments &InArguments ) noexcept
{
    LUMEN_EXPECT( Name, RequireName( InArguments.Name ) );
    return Mods.Reload( Name );
}

/* */

Lumen::Script::TScriptResult<Lumen::FString>
Lumen::Scripting::FModConsoleCommands::OnOpen ( const FModNameArguments &InArguments ) noexcept
{
    LUMEN_EXPECT( Name, RequireName( InArguments.Name ) );
    return Mods.Open( Name );
}

/* */

Lumen::Script::TScriptResult<Lumen::FString>
Lumen::Scripting::FModConsoleCommands::OnAttach ( const FModNameArguments &InArguments ) noexcept
{
    LUMEN_EXPECT( Name, RequireName( InArguments.Name ) );
    return Mods.Attach( Name );
}

/* */

Lumen::Script::TScriptResult<Lumen::FString>
Lumen::Scripting::FModConsoleCommands::OnDetach ( const Runtime::FConsoleNoArguments & /** InArguments */ ) noexcept
{
    return Mods.Detach();
}

/* */

Lumen::Script::TScriptResult<Lumen::FString>
Lumen::Scripting::FModConsoleCommands::OnGrant ( const FModGrantArguments &InArguments ) noexcept
{
    LUMEN_EXPECT( Name, RequireName( InArguments.Name ) );
    return Mods.Grant( Name, InArguments.Pattern );
}
