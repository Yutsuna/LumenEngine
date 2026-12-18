/**
 * @file ReplConsoleCommands.cpp
 * @brief The console commands that run script.
 */

#include <Repl/ReplConsoleCommands.hpp>

#include <Algo/ForEach.hpp>

#include <Filesystem/File.hpp>
#include <Filesystem/Path.hpp>

#include <Parser/ParserValue.hpp>

#include <Scripting/ScriptApi.hpp>

#include <String/StringUtils.hpp>

#include <format>

/**
 * Private
 */

namespace
{

/** @brief The global every language gives the API (`Lumen.Renderer.CreatePrimitive`). */
inline constexpr Lumen::FStringView ApiRoot = "Lumen";

/* */

/** @brief Nothing for no value (the console prints nothing), the value for one, an array for several. */
Lumen::Script::FValue ToReplValue ( Lumen::TVector<Lumen::Script::FValue> InValues ) noexcept
{
    if ( InValues.empty() )
    {
        return Lumen::Script::FValue::MakeString( {} );
    }
    if ( InValues.size() == 1ULL )
    {
        return std::move( InValues.front() );
    }

    Lumen::Script::FValue Array = Lumen::Script::FValue::MakeArray();
    Array.Items                 = std::move( InValues );
    return Array;
}

/* */

/** @brief Whether InText starts with InPrefix, whatever the case: the completion forgives a mistyped one. */
Lumen::Bool StartsWithIgnoreCase ( const Lumen::FStringView InText, const Lumen::FStringView InPrefix ) noexcept
{
    return InText.size() >= InPrefix.size() and Lumen::EqualsIgnoreCase( InText.substr( 0ULL, InPrefix.size() ), InPrefix );
}

/* */

/** @brief The identifier path (`Lumen.Rend`) the text ends with; empty when it ends with anything else. */
Lumen::FStringView TrailingPath ( const Lumen::FStringView InText ) noexcept
{
    Lumen::USize Start = InText.size();
    while ( Start > 0ULL and ( Lumen::IsAsciiIdentifierChar( InText[Start - 1ULL] ) or InText[Start - 1ULL] == '.' ) )
    {
        --Start;
    }
    return InText.substr( Start );
}

} // namespace

/**
 * Public
 */

Lumen::Scripting::FReplConsoleCommands::FReplConsoleCommands ( Filesystem::IFileSystem &InFileSystem,
                                                               FScriptLanguageCatalog &InLanguages,
                                                               FScriptRepl &InRepl ) noexcept
    : FileSystem( InFileSystem ), Languages( InLanguages ), Repl( InRepl )
{
    /* */
}

/* */

Lumen::Runtime::TRuntimeResult<void>
Lumen::Scripting::FReplConsoleCommands::Register ( Runtime::FConsoleRegistrar &InConsole ) noexcept
{
    LUMEN_TRY( InConsole.RawCommand( "lua",
                                     "Runs script text in the attached mod, else in the console's own context; an expression "
                                     "prints its value. Alone, every following line is script until .exit.",
                                     this, &FReplConsoleCommands::OnLua, &FReplConsoleCommands::OnPrompt,
                                     &FReplConsoleCommands::OnComplete ) );
    LUMEN_TRY( InConsole.Command( "run", "Runs a script file in the attached mod, else in the console's own context.", this,
                                  &FReplConsoleCommands::OnRun ) );
    return {};
}

/**
 * Private
 */

Lumen::Script::TScriptResult<Lumen::Script::FValue>
Lumen::Scripting::FReplConsoleCommands::OnLua ( const FStringView InText ) noexcept
{
    LUMEN_EXPECT( Reply, Repl.Run( FModExecuteRequest{
                             .Mod = {}, .Source = FString( InText ), .ChunkName = "console", .bAsExpression = true } ) );
    return ToReplValue( std::move( Reply.Values ) );
}

/* */

Lumen::Script::TScriptResult<Lumen::FString>
Lumen::Scripting::FReplConsoleCommands::OnRun ( const FRunArguments &InArguments ) noexcept
{
    if ( InArguments.File.empty() )
    {
        return Script::MakeScriptFailure( Script::EScriptErrorCode::InvalidArguments, "run needs a script file." );
    }

    /** NOTE: The target runs one language: a file of another is refused rather than fed to the wrong parser. */
    const Filesystem::FPath File( InArguments.File );
    if ( not File.HasExtension() )
    {
        return Script::MakeScriptFailure( Script::EScriptErrorCode::InvalidArguments,
                                          std::format( "'{}' has no extension: it says which language reads the file.", File ) );
    }
    const IScriptLanguage *const Language = Languages.FindByExtension( FString( "." ) + FString( File.GetExtension() ) );
    if ( Language == nullptr )
    {
        return Script::MakeScriptFailure( Script::EScriptErrorCode::UnknownName,
                                          std::format( "no registered language reads the extension of '{}'.", File ) );
    }
    if ( not EqualsIgnoreCase( Language->GetName(), Repl.GetTargetLanguage() ) )
    {
        return Script::MakeScriptFailure( Script::EScriptErrorCode::Rejected,
                                          std::format( "'{}' is {} script and the console runs {} (mod.attach changes it).", File,
                                                       Language->GetName(), Repl.GetTargetLanguage() ) );
    }

    auto Source = Filesystem::FFile::ReadAllText( FileSystem, File );
    if ( not Source )
    {
        return Script::MakeScriptFailure( Script::EScriptErrorCode::Unavailable, std::format( "'{}' cannot be read.", File ) );
    }

    LUMEN_TRY( Repl.Run( FModExecuteRequest{ .Mod = {}, .Source = std::move( *Source ), .ChunkName = File.ToString() } ) );
    return FString( std::format( "ran '{}'", File ) );
}

/* */

Lumen::FString Lumen::Scripting::FReplConsoleCommands::OnPrompt () const noexcept
{
    return Repl.GetPrompt();
}

/* */

void Lumen::Scripting::FReplConsoleCommands::OnComplete ( const FStringView InText,
                                                          TVector<FString> &OutCompletions ) const noexcept
{
    const FStringView Path                 = TrailingPath( InText );
    const TSharedPtr<const FScriptApi> Api = Repl.GetTargetApi();
    if ( Path.empty() or not Api )
    {
        return;
    }
    const FString Before( InText.substr( 0ULL, InText.size() - Path.size() ) );

    /** NOTE: `Lum` completes the root; `Lumen.Re` its namespaces; `Lumen.Renderer.Cre` that namespace's functions. */
    if ( Path.find( '.' ) == FStringView::npos )
    {
        if ( ApiRoot.size() > Path.size() and StartsWithIgnoreCase( ApiRoot, Path ) )
        {
            OutCompletions.push_back( Before + FString( ApiRoot ) );
        }
        return;
    }
    if ( not StartsWithIgnoreCase( Path, ApiRoot ) or Path.size() == ApiRoot.size() or Path[ApiRoot.size()] != '.' )
    {
        return;
    }

    const FStringView Member = Path.substr( ApiRoot.size() + 1ULL );
    const USize Dot          = Member.find( '.' );
    if ( Dot == FStringView::npos )
    {
        Algo::ForEach( Api->ListNamespaces(), [&] ( const FString &InNamespace )
        {
            if ( StartsWithIgnoreCase( InNamespace, Member ) )
            {
                OutCompletions.push_back( Before + FString( ApiRoot ) + "." + InNamespace );
            }
        } );
        return;
    }

    const FStringView Namespace = Member.substr( 0ULL, Dot );
    const FStringView Partial   = Member.substr( Dot + 1ULL );
    Algo::ForEach( Api->List(), [&] ( const FScriptApiEntry &InEntry )
    {
        if ( EqualsIgnoreCase( InEntry.Namespace, Namespace ) and StartsWithIgnoreCase( InEntry.Member, Partial ) )
        {
            OutCompletions.push_back( Before + FString( ApiRoot ) + "." + InEntry.Namespace + "." + InEntry.Member );
        }
    } );
}
