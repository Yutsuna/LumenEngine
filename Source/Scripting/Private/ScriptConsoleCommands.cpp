/**
 * @file ScriptConsoleCommands.cpp
 * @brief Console views of the script API and of the registered languages.
 */

#include <ScriptConsoleCommands.hpp>

#include <Meta/Reflection.hpp>

#include <Parser/ParserJSON.hpp>

#include <Scripting/ScriptApi.hpp>

#include <String/StringUtils.hpp>

#include <format>

/**
 * Private
 */

namespace
{

/** @brief `Renderer.CreatePrimitive  Request  FPrimitiveDesc -> FGeometryHandle`. */
Lumen::FString DescribeEntry ( const Lumen::Scripting::FScriptApiEntry &InEntry ) noexcept
{
    const Lumen::Runtime::FBusScriptCodec &Codec = *InEntry.Codec;
    if ( Codec.Contract == Lumen::Runtime::EBusContract::Request )
    {
        return std::format( "{}  Request  {} -> {}", InEntry.QualifiedName, Codec.PayloadType, Codec.ReplyType );
    }
    return std::format( "{}  {}  {}", InEntry.QualifiedName, Lumen::Meta::EnumName( Codec.Contract ), Codec.PayloadType );
}

} // namespace

/**
 * Public
 */

Lumen::Scripting::FScriptConsoleCommands::FScriptConsoleCommands ( Runtime::FEngineBus &InBus,
                                                                   FScriptLanguageCatalog &InCatalog ) noexcept
    : Bus( InBus ), Catalog( InCatalog )
{
    /* */
}

/* */

Lumen::Runtime::TRuntimeResult<void>
Lumen::Scripting::FScriptConsoleCommands::Register ( Runtime::FConsoleRegistrar &InConsole ) noexcept
{
    LUMEN_TRY( InConsole.Command( "script.languages", "Lists the registered script languages and their file extensions.", this,
                                  &FScriptConsoleCommands::OnLanguages ) );
    LUMEN_TRY( InConsole.Command( "script.api",
                                  "Lists what scripts can use as Lumen.<Namespace>.<Function>: the namespaces, one namespace's "
                                  "functions, or the schema of one function.",
                                  this, &FScriptConsoleCommands::OnApi ) );
    return {};
}

/**
 * Private
 */

Lumen::Script::TScriptResult<Lumen::FString>
Lumen::Scripting::FScriptConsoleCommands::OnLanguages ( const Runtime::FConsoleNoArguments & /** InArguments */ ) noexcept
{
    const TVector<IScriptLanguage *> Languages = Catalog.List();
    if ( Languages.empty() )
    {
        return FString( "no script language is registered" );
    }

    FString Text;
    for ( const IScriptLanguage *const Language : Languages )
    {
        FString Extensions;
        Algo::ForEach( Language->GetExtensions(), [&Extensions] ( const FStringView Extension )
        {
            Extensions += Extensions.empty() ? "" : " ";
            Extensions += Extension;
        } );
        AppendLine( Text, std::format( "{}  {}", Language->GetName(), Extensions ) );
    }
    return Text;
}

/* */

Lumen::Script::TScriptResult<Lumen::FString>
Lumen::Scripting::FScriptConsoleCommands::OnApi ( const FScriptApiArguments &InArguments ) noexcept
{
    const FScriptApi Api( Bus, "Console", FScriptPermissions::AllowEverything() );

    if ( InArguments.Name.empty() )
    {
        const TVector<FString> Namespaces = Api.ListNamespaces();
        if ( Namespaces.empty() )
        {
            return FString( "no topic is scriptable" );
        }

        FString Text;
        for ( const FString &Namespace : Namespaces )
        {
            AppendLine( Text, std::format( "{}  ({} functions)", Namespace, Api.List( Namespace ).size() ) );
        }
        return Text;
    }

    /**
     * INFO: A namespace is matched in any case, as the console matches everything it is typed; a function is matched
     *       exactly, because that is the spelling a script must use.
     */
    for ( const FString &Namespace : Api.ListNamespaces() )
    {
        if ( not EqualsIgnoreCase( Namespace, InArguments.Name ) )
        {
            continue;
        }
        FString Text;
        for ( const FScriptApiEntry &Entry : Api.List( Namespace ) )
        {
            AppendLine( Text, DescribeEntry( Entry ) );
        }
        return Text;
    }

    LUMEN_EXPECT( Entry, Api.Find( InArguments.Name ) );
    LUMEN_EXPECT( Schema, Api.Describe( InArguments.Name ) );
    FString Text = DescribeEntry( Entry );
    AppendLine( Text, Parser::WriteJSON( Schema, Parser::FJSONOptions{ .bPretty = true, .IndentSize = 2ULL } ) );
    return Text;
}
