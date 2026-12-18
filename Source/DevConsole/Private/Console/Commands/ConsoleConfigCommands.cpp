/**
 * @file ConsoleConfigCommands.cpp
 * @brief `get` and `set`.
 */

#include <Console/Commands/ConsoleConfigCommands.hpp>

#include <Console/ConsoleFormat.hpp>

#include <Parser/ParserPath.hpp>

#include <format>

/**
 * Private
 */

namespace
{

inline Lumen::TUnexpected<Lumen::Script::FScriptError> Refuse ( const Lumen::Script::EScriptErrorCode InCode,
                                                                Lumen::FString InMessage ) noexcept
{
    return Lumen::MakeUnexpected( Lumen::Script::FScriptError{ .Code = InCode, .Message = std::move( InMessage ) } );
}

} // namespace

/**
 * Public
 */

Lumen::DevConsole::FConsoleConfigCommands::FConsoleConfigCommands ( FConsoleRegistry &InRegistry,
                                                                    FConsoleInterpreter &InInterpreter,
                                                                    const Parser::FParserValue &InConfig ) noexcept
    : Registry( InRegistry ), Interpreter( InInterpreter ), Config( InConfig )
{
    /* */
}

/* */

Lumen::Runtime::TRuntimeResult<void>
Lumen::DevConsole::FConsoleConfigCommands::Register ( Runtime::FConsoleRegistrar &InConsole ) noexcept
{
    LUMEN_TRY( InConsole.Command( "get", "Prints a variable, or a value of the startup configuration.", this,
                                  &FConsoleConfigCommands::OnGet ) );
    LUMEN_TRY( InConsole.Command( "set", "Writes a variable; the startup configuration is not writable.", this,
                                  &FConsoleConfigCommands::OnSet ) );
    return {};
}

/**
 * Private
 */

Lumen::Script::TScriptResult<Lumen::FString>
Lumen::DevConsole::FConsoleConfigCommands::OnGet ( const FGetArguments &InArguments ) noexcept
{
    if ( const FConsoleVariable *const Variable = Registry.FindVariable( InArguments.Path ); Variable != nullptr )
    {
        return Interpreter.ReadVariable( InArguments.Path, *Variable );
    }

    const Parser::FParserValue *const Value = Parser::FindPath( Config, InArguments.Path );
    if ( Value == nullptr )
    {
        return Refuse( Script::EScriptErrorCode::UnknownName,
                       std::format( "'{}' is neither a variable nor a path of the configuration", InArguments.Path ) );
    }
    return std::format( "{} = {}", InArguments.Path, FormatConsoleValue( *Value ) );
}

/* */

Lumen::Script::TScriptResult<Lumen::FString>
Lumen::DevConsole::FConsoleConfigCommands::OnSet ( const FSetArguments &InArguments ) noexcept
{
    if ( const FConsoleVariable *const Variable = Registry.FindVariable( InArguments.Path ); Variable != nullptr )
    {
        return Interpreter.WriteVariable( InArguments.Path, *Variable, InArguments.Value );
    }

    if ( Parser::FindPath( Config, InArguments.Path ) == nullptr )
    {
        return Refuse( Script::EScriptErrorCode::UnknownName,
                       std::format( "'{}' is neither a variable nor a path of the configuration", InArguments.Path ) );
    }
    return Refuse( Script::EScriptErrorCode::RequiresRestart,
                   std::format( "'{}' is read when the engine starts: pass --{}=<value> or set it in the configuration file",
                                InArguments.Path, InArguments.Path ) );
}
