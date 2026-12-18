/**
 * @file ConsoleConfigCommands.cpp
 * @brief `get` and `set`.
 */

#include <Console/Commands/ConsoleConfigCommands.hpp>

#include <Console/ConsoleError.hpp>
#include <Console/ConsoleFormat.hpp>

#include <Parser/ParserPath.hpp>

#include <format>

/**
 * Private
 */

namespace
{

/** @brief A variable when one owns InPath, otherwise its node in the startup configuration. */
struct FConfigTarget final
{
    const Lumen::DevConsole::FConsoleVariable *Variable = nullptr;
    const Lumen::Parser::FParserValue *ConfigValue      = nullptr;
};

/* */

Lumen::Script::TScriptResult<FConfigTarget> ResolveConfigTarget ( Lumen::DevConsole::FConsoleRegistry &InRegistry,
                                                                  const Lumen::Parser::FParserValue &InConfig,
                                                                  const Lumen::FStringView InPath ) noexcept
{
    if ( const auto *Variable = InRegistry.FindVariable( InPath ); Variable != nullptr )
    {
        return FConfigTarget{ .Variable = Variable };
    }
    if ( const auto *Value = Lumen::Parser::FindPath( InConfig, InPath ); Value != nullptr )
    {
        return FConfigTarget{ .ConfigValue = Value };
    }
    return Lumen::DevConsole::MakeConsoleRefusal(
        Lumen::Script::EScriptErrorCode::UnknownName,
        std::format( "'{}' is neither a variable nor a path of the configuration", InPath ) );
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
    LUMEN_EXPECT( Target, ResolveConfigTarget( Registry, Config, InArguments.Path ) );
    if ( Target.Variable != nullptr )
    {
        return Interpreter.ReadVariable( InArguments.Path, *Target.Variable );
    }
    return std::format( "{} = {}", InArguments.Path, FormatConsoleValue( *Target.ConfigValue ) );
}

/* */

Lumen::Script::TScriptResult<Lumen::FString>
Lumen::DevConsole::FConsoleConfigCommands::OnSet ( const FSetArguments &InArguments ) noexcept
{
    LUMEN_EXPECT( Target, ResolveConfigTarget( Registry, Config, InArguments.Path ) );
    if ( Target.Variable != nullptr )
    {
        return Interpreter.WriteVariable( InArguments.Path, *Target.Variable, InArguments.Value );
    }
    return MakeConsoleRefusal(
        Script::EScriptErrorCode::RequiresRestart,
        std::format( "'{}' is read when the engine starts: pass --{}=<value> or set it in the configuration file",
                     InArguments.Path, InArguments.Path ) );
}
