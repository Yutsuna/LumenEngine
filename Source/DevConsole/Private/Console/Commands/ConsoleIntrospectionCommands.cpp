/**
 * @file ConsoleIntrospectionCommands.cpp
 * @brief `help` and `list`.
 */

#include <Console/Commands/ConsoleIntrospectionCommands.hpp>

#include <Algo/ForEach.hpp>

#include <Console/ConsoleCompletion.hpp>
#include <Console/ConsoleFormat.hpp>
#include <Console/ConsoleTopics.hpp>

#include <Meta/Reflection.hpp>

#include <format>

/**
 * Private
 */

namespace
{

/** @brief The width of the longest of InNames, to align a column. */
inline Lumen::USize WidestName ( const Lumen::TVector<Lumen::FString> &InNames ) noexcept
{
    Lumen::USize Width = 0ULL;
    Lumen::Algo::ForEach( InNames, [&Width] ( const Lumen::FString &InName ) noexcept
    {
        Width = InName.size() > Width ? InName.size() : Width;
    } );
    return Width;
}

} // namespace

/**
 * Public
 */

Lumen::DevConsole::FConsoleIntrospectionCommands::FConsoleIntrospectionCommands (
    Runtime::FEngineBus &InBus, FConsoleRegistry &InRegistry, const FConsoleInterpreter &InInterpreter ) noexcept
    : Bus( InBus ), Registry( InRegistry ), Interpreter( InInterpreter )
{
    /* */
}

/* */

Lumen::Runtime::TRuntimeResult<void>
Lumen::DevConsole::FConsoleIntrospectionCommands::Register ( Runtime::FConsoleRegistrar &InConsole ) noexcept
{
    LUMEN_TRY( InConsole.Command( "help", "Describes a command, a variable or a scriptable topic; alone, lists them.", this,
                                  &FConsoleIntrospectionCommands::OnHelp ) );
    LUMEN_TRY( InConsole.Command( "list", "Lists the names of commands, variables and scriptable topics.", this,
                                  &FConsoleIntrospectionCommands::OnList ) );
    return {};
}

/**
 * Private
 */

Lumen::Script::TScriptResult<Lumen::FString>
Lumen::DevConsole::FConsoleIntrospectionCommands::OnHelp ( const FHelpArguments &InArguments ) noexcept
{
    if ( InArguments.Name.empty() )
    {
        return Overview();
    }

    const FStringView Name = InArguments.Name;
    if ( const FConsoleCommand *const Command = Registry.FindCommand( Name );
         Command != nullptr and Interpreter.IsAllowed( Command->Flags ) )
    {
        FString Text = std::format( "{} (command)\n  {}\n", Name, Command->Help );
        if ( not Command->Usage.empty() )
        {
            Text += "Arguments:\n";
            Text += Command->Usage;
        }
        return Text;
    }

    if ( const FConsoleVariable *const Variable = Registry.FindVariable( Name );
         Variable != nullptr and Interpreter.IsAllowed( Variable->Flags ) )
    {
        FString Text = std::format( "{} (variable, {}{})\n  {}", Name, Variable->TypeName,
                                    Variable->Set == nullptr ? ", read-only" : "", Variable->Help );
        if ( Variable->ListValues != nullptr )
        {
            TVector<FString> Values;
            Variable->ListValues( Variable->Context, Values );
            Text += "\nAccepted values:";
            Algo::ForEach( Values, [&Text] ( const FString &InValue )
            {
                Text += ' ';
                Text += InValue;
            } );
        }
        return Text;
    }

    const TOptional<Runtime::FBusScriptTopic> Topic = FindConsoleTopic( Bus, Name );
    if ( not Topic )
    {
        return MakeUnexpected(
            Script::FScriptError{ .Code    = Script::EScriptErrorCode::UnknownName,
                                  .Message = std::format( "nothing is called '{}'; 'list' shows the names", Name ) } );
    }

    const Runtime::FBusScriptCodec &Codec = *Topic->Codec;
    FString Text = std::format( "{} ({} topic)\n  payload {}", Topic->Name, Meta::EnumName( Codec.Contract ), Codec.PayloadType );
    if ( Codec.Contract == Runtime::EBusContract::Request )
    {
        Text += std::format( ", reply {}", Codec.ReplyType );
    }
    if ( Codec.Schema != nullptr )
    {
        Text += "\nFields:\n";
        Text += FormatConsoleValue( Codec.Schema() );
    }
    return Text;
}

/* */

Lumen::Script::TScriptResult<Lumen::FString>
Lumen::DevConsole::FConsoleIntrospectionCommands::OnList ( const FListArguments &InArguments ) noexcept
{
    TVector<FString> Names;
    Registry.ForEachCommand( [&Names, this] ( const FStringView InName, const FConsoleCommand &InCommand )
    {
        if ( Interpreter.IsAllowed( InCommand.Flags ) )
        {
            Names.emplace_back( InName );
        }
    } );
    Registry.ForEachVariable( [&Names, this] ( const FStringView InName, const FConsoleVariable &InVariable )
    {
        if ( Interpreter.IsAllowed( InVariable.Flags ) )
        {
            Names.emplace_back( InName );
        }
    } );
    Algo::ForEach( Bus.ListScriptTopics(), [&Names] ( const Runtime::FBusScriptTopic &InTopic )
    {
        Names.push_back( InTopic.Name );
    } );

    const TVector<FString> Matches = CompleteConsolePrefix( Names, InArguments.Prefix );
    if ( Matches.empty() )
    {
        return FString( "nothing starts with that" );
    }

    const USize Width = WidestName( Matches );
    FString Text;
    Algo::ForEach( Matches, [&] ( const FString &InName )
    {
        FStringView Kind = "variable";
        if ( Registry.FindCommand( InName ) != nullptr )
        {
            Kind = "command";
        }
        else if ( Registry.FindVariable( InName ) == nullptr )
        {
            const TOptional<Runtime::FBusScriptTopic> Topic = FindConsoleTopic( Bus, InName );
            Kind = Topic ? Meta::EnumName( Topic->Codec->Contract ) : FStringView( "?" );
        }
        Text += std::format( "{:<{}}  {}\n", InName, Width, Kind );
    } );
    Text.pop_back();
    return Text;
}

/* */

Lumen::FString Lumen::DevConsole::FConsoleIntrospectionCommands::Overview () noexcept
{
    TVector<FString> Commands;
    TVector<FString> Variables;
    Registry.ForEachCommand( [&Commands, this] ( const FStringView InName, const FConsoleCommand &InCommand )
    {
        if ( Interpreter.IsAllowed( InCommand.Flags ) )
        {
            Commands.emplace_back( InName );
        }
    } );
    Registry.ForEachVariable( [&Variables, this] ( const FStringView InName, const FConsoleVariable &InVariable )
    {
        if ( Interpreter.IsAllowed( InVariable.Flags ) )
        {
            Variables.emplace_back( InName );
        }
    } );

    const auto Describe = [this] ( const TVector<FString> &InNames, const Bool bInCommands ) noexcept -> FString
    {
        const TVector<FString> Sorted = CompleteConsolePrefix( InNames, {} );
        const USize Width             = WidestName( Sorted );
        FString Text;
        Algo::ForEach( Sorted, [&] ( const FString &InName )
        {
            const FStringView Help = bInCommands ? FStringView( Registry.FindCommand( InName )->Help )
                                                 : FStringView( Registry.FindVariable( InName )->Help );
            Text += std::format( "  {:<{}}  {}\n", InName, Width, Help );
        } );
        return Text;
    };

    FString Text = "Commands:\n";
    Text += Describe( Commands, true );
    Text += "Variables:\n";
    Text += Describe( Variables, false );
    Text += "'help <name>' describes one name; 'list [prefix]' browses names, scriptable bus topics included;\n";
    Text += "'call <Topic> [json]' calls one.";
    return Text;
}
