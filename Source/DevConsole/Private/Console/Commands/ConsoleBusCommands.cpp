/**
 * @file ConsoleBusCommands.cpp
 * @brief `call`, `handles` and `release`.
 */

#include <Console/Commands/ConsoleBusCommands.hpp>

#include <Console/ConsoleFormat.hpp>
#include <Console/ConsoleTopics.hpp>

#include <Parser/ParserJSON.hpp>

#include <String/StringUtils.hpp>

#include <format>

/**
 * Public
 */

Lumen::DevConsole::FConsoleBusCommands::FConsoleBusCommands ( Runtime::FEngineBus &InBus, const FStringView InOwner ) noexcept
    : Bus( InBus ), Owner( InOwner )
{
    /* */
}

/* */

Lumen::Runtime::TRuntimeResult<void>
Lumen::DevConsole::FConsoleBusCommands::Register ( Runtime::FConsoleRegistrar &InConsole ) noexcept
{
    LUMEN_TRY( InConsole.Command( "call", "Calls an engine request or command topic by name; 'list' shows them.", this,
                                  &FConsoleBusCommands::OnCall ) );
    LUMEN_TRY( InConsole.Command( "handles", "Lists the objects `call` returned and still keeps.", this,
                                  &FConsoleBusCommands::OnHandles ) );
    LUMEN_TRY( InConsole.Command( "release", "Drops one kept object, releasing it once nothing else holds it.", this,
                                  &FConsoleBusCommands::OnRelease ) );
    return {};
}

/* */

void Lumen::DevConsole::FConsoleBusCommands::ReleaseAll () noexcept
{
    Handles.Clear();
}

/**
 * Private
 */

Lumen::Script::TScriptResult<Lumen::FString>
Lumen::DevConsole::FConsoleBusCommands::OnCall ( const FCallArguments &InArguments ) noexcept
{
    const TOptional<Runtime::FBusScriptTopic> Topic = FindConsoleTopic( Bus, InArguments.Topic );
    if ( not Topic )
    {
        return Script::MakeScriptFailure(
            Script::EScriptErrorCode::UnknownName,
            std::format( "no scriptable topic is called '{}'; 'list' shows them", InArguments.Topic ) );
    }

    Script::FValue Payload = Script::FValue::MakeNull();
    if ( not InArguments.Payload.empty() )
    {
        if ( InArguments.Payload.starts_with( '{' ) or InArguments.Payload.starts_with( '[' ) )
        {
            const auto Parsed = Parser::ReadJSON( InArguments.Payload );
            if ( not Parsed ) [[unlikely]]
            {
                return MakeUnexpected( ConvertError( Internal::TErrorTag<Script::FScriptError>{}, Parsed.Error() ) );
            }
            Payload = *Parsed;
        }
        else
        {
            Payload = Script::ParseLiteral( InArguments.Payload );
        }
    }
    Handles.Resolve( Payload );

    const Runtime::FBusScriptCodec &Codec = *Topic->Codec;
    Script::FCallArena Arena;
    switch ( Codec.Contract )
    {
    case Runtime::EBusContract::Request:
    {
        const Runtime::FBusRequestContext Context{ .Caller = Owner };
        LUMEN_EXPECT( Reply, Codec.Request( Bus, Topic->Name, Context, Payload, Arena ) );

        if ( Reply.Kind == Parser::EValueKind::Opaque )
        {
            const FStringView TypeName = Reply.Opaque->GetTypeName();
            return std::format( "{} ({})", Handles.Stash( Reply ), TypeName );
        }
        static_cast<void>( Handles.Stash( Reply ) );
        return Reply.Kind == Parser::EValueKind::Null ? FString( "ok" ) : FormatConsoleValue( Reply );
    }
    case Runtime::EBusContract::Command:
        LUMEN_TRY( Codec.Send( Bus, Topic->Name, Payload, Arena ) );
        return FString( "sent" );
    case Runtime::EBusContract::Event:
        break;
    }
    return Script::MakeScriptFailure( Script::EScriptErrorCode::InvalidArguments,
                                      std::format( "'{}' is an event: it is observed, not called", Topic->Name ) );
}

/* */

Lumen::Script::TScriptResult<Lumen::FString>
Lumen::DevConsole::FConsoleBusCommands::OnHandles ( const Runtime::FConsoleNoArguments & ) noexcept
{
    if ( Handles.GetCount() == 0ULL )
    {
        return FString( "no object is kept" );
    }

    FString Text;
    Handles.ForEach( [&Text] ( const FString &InName, const FStringView InType )
    {
        AppendLine( Text, std::format( "{}  {}", InName, InType ) );
    } );
    return Text;
}

/* */

Lumen::Script::TScriptResult<Lumen::FString>
Lumen::DevConsole::FConsoleBusCommands::OnRelease ( const FReleaseArguments &InArguments ) noexcept
{
    if ( not Handles.Release( InArguments.Handle ) )
    {
        return Script::MakeScriptFailure( Script::EScriptErrorCode::UnknownName,
                                          std::format( "'{}' names no kept object; 'handles' lists them", InArguments.Handle ) );
    }
    return std::format( "released {}", InArguments.Handle );
}
