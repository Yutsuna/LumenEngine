/**
 * @file ConsoleSessionCommands.cpp
 * @brief `echo`, `clear`, `history` and `exec`.
 */

#include <Console/Commands/ConsoleSessionCommands.hpp>

#include <Filesystem/File.hpp>
#include <Filesystem/Path.hpp>

#include <Meta/Reflection.hpp>

#include <String/StringUtils.hpp>
#include <String/TextScanner.hpp>

#include <format>

/**
 * Private
 */

namespace
{

/** @brief Whether InLine does nothing: blank, or a comment. */
inline Lumen::Bool IsIdleLine ( const Lumen::FStringView InLine ) noexcept
{
    Lumen::FStringView Text = InLine;
    while ( not Text.empty() and Lumen::IsSpace( Text.front() ) )
    {
        Text.remove_prefix( 1ULL );
    }
    return Text.empty() or Text.starts_with( "//" ) or Text.starts_with( '#' );
}

} // namespace

/**
 * Public
 */

Lumen::DevConsole::FConsoleSessionCommands::FConsoleSessionCommands ( FConsoleInterpreter &InInterpreter,
                                                                      const FConsoleHistory &InHistory,
                                                                      Filesystem::IFileSystem &InFileSystem,
                                                                      TFunction<void()> InClearOutput ) noexcept
    : Interpreter( InInterpreter ), History( InHistory ), FileSystem( InFileSystem ), ClearOutput( std::move( InClearOutput ) )
{
    /* */
}

/* */

Lumen::Runtime::TRuntimeResult<void>
Lumen::DevConsole::FConsoleSessionCommands::Register ( Runtime::FConsoleRegistrar &InConsole ) noexcept
{
    LUMEN_TRY( InConsole.Command( "echo", "Prints its text.", this, &FConsoleSessionCommands::OnEcho ) );
    LUMEN_TRY( InConsole.Command( "clear", "Empties the console.", this, &FConsoleSessionCommands::OnClear ) );
    LUMEN_TRY( InConsole.Command( "history", "Lists the lines executed so far.", this, &FConsoleSessionCommands::OnHistory ) );
    LUMEN_TRY( InConsole.Command( "exec", "Executes the lines of a text file.", this, &FConsoleSessionCommands::OnExec ) );
    return {};
}

/**
 * Private
 */

Lumen::Script::TScriptResult<Lumen::FString>
Lumen::DevConsole::FConsoleSessionCommands::OnEcho ( const FEchoArguments &InArguments ) noexcept
{
    return InArguments.Text;
}

/* */

Lumen::Script::TScriptResult<Lumen::FString> Lumen::DevConsole::FConsoleSessionCommands::OnClear ( const FNoArguments & ) noexcept
{
    if ( ClearOutput )
    {
        ClearOutput();
    }
    return FString{};
}

/* */

Lumen::Script::TScriptResult<Lumen::FString>
Lumen::DevConsole::FConsoleSessionCommands::OnHistory ( const FNoArguments & ) noexcept
{
    const TSpan<const FString> Lines = History.GetLines();
    if ( Lines.empty() )
    {
        return FString( "the history is empty" );
    }

    FString Text;
    for ( USize Index = 0ULL; Index < Lines.size(); ++Index )
    {
        Text += std::format( "{:>4}  {}\n", Index + 1ULL, Lines[Index] );
    }
    Text.pop_back();
    return Text;
}

/* */

Lumen::Script::TScriptResult<Lumen::FString>
Lumen::DevConsole::FConsoleSessionCommands::OnExec ( const FExecArguments &InArguments ) noexcept
{
    const TExpected<FString, Filesystem::EFileError> Content =
        Filesystem::FFile::ReadAllText( FileSystem, Filesystem::FPath( InArguments.File ) );
    if ( not Content )
    {
        return MakeUnexpected( Script::FScriptError{
            .Code    = Script::EScriptErrorCode::Unavailable,
            .Message = std::format( "cannot read '{}': {}", InArguments.File, Meta::EnumName( Content.Error() ) ),
        } );
    }

    FString Output;
    FTextScanner Scanner( *Content );
    while ( not Scanner.AtEnd() )
    {
        const FTextLine Line = Scanner.ReadLine();
        if ( IsIdleLine( Line.Text ) )
        {
            continue;
        }

        FConsoleExecution Execution = Interpreter.Execute( Line.Text );
        for ( const FString &Answer : Execution.Answers )
        {
            Output += Answer;
            Output += '\n';
        }
        if ( Execution.Error )
        {
            return MakeUnexpected( Script::FScriptError{
                .Code    = Execution.Error->Code,
                .Message = std::format( "{}:{}: {}", InArguments.File, Line.Line, Execution.Error->Message ),
            } );
        }
    }

    if ( not Output.empty() )
    {
        Output.pop_back();
    }
    return Output;
}
