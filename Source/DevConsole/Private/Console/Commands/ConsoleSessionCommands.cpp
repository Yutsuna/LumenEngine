/**
 * @file ConsoleSessionCommands.cpp
 * @brief `echo`, `clear`, `history` and `exec`.
 */

#include <Console/Commands/ConsoleSessionCommands.hpp>

#include <Console/ConsoleError.hpp>
#include <Console/ConsoleFormat.hpp>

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
    Text.remove_prefix( Lumen::SkipWhitespace( Text ) );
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

Lumen::Script::TScriptResult<Lumen::FString>
Lumen::DevConsole::FConsoleSessionCommands::OnClear ( const Runtime::FConsoleNoArguments & ) noexcept
{
    if ( ClearOutput )
    {
        ClearOutput();
    }
    return FString{};
}

/* */

Lumen::Script::TScriptResult<Lumen::FString>
Lumen::DevConsole::FConsoleSessionCommands::OnHistory ( const Runtime::FConsoleNoArguments & ) noexcept
{
    const TSpan<const FString> Lines = History.GetLines();
    if ( Lines.empty() )
    {
        return FString( "the history is empty" );
    }

    FString Text;
    for ( USize Index = 0ULL; Index < Lines.size(); ++Index )
    {
        AppendConsoleLine( Text, std::format( "{:>4}  {}", Index + 1ULL, Lines[Index] ) );
    }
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
        return MakeConsoleRefusal( Script::EScriptErrorCode::Unavailable,
                                   std::format( "cannot read '{}': {}", InArguments.File, Meta::EnumName( Content.Error() ) ) );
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
            AppendConsoleLine( Output, Answer );
        }
        if ( Execution.Error )
        {
            return MakeConsoleRefusal( Execution.Error->Code,
                                       std::format( "{}:{}: {}", InArguments.File, Line.Line, Execution.Error->Message ) );
        }
    }
    return Output;
}
