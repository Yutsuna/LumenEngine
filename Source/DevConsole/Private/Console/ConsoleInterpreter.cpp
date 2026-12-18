/**
 * @file ConsoleInterpreter.cpp
 * @brief Console line execution.
 */

#include <Console/ConsoleInterpreter.hpp>

#include <Algo/ForEach.hpp>

#include <Console/ConsoleCompletion.hpp>
#include <Console/ConsoleFormat.hpp>

#include <format>

/**
 * Private
 */

namespace
{

inline constexpr Lumen::USize MaxSuggestions = 5ULL;

/* */

inline Lumen::TUnexpected<Lumen::Script::FScriptError> Refuse ( const Lumen::Script::EScriptErrorCode InCode,
                                                                Lumen::FString InMessage ) noexcept
{
    return Lumen::MakeUnexpected( Lumen::Script::FScriptError{ .Code = InCode, .Message = std::move( InMessage ) } );
}

/* */

/** @brief Keeps the nesting depth of the interpreter for the duration of one execution. */
class FDepthScope final
{
public:

    explicit FDepthScope ( Lumen::UInt32 &InOutDepth ) noexcept : Depth( InOutDepth )
    {
        ++Depth;
    }

    FDepthScope ( const FDepthScope & )           = delete;
    FDepthScope &operator=( const FDepthScope & ) = delete;

    ~FDepthScope () noexcept
    {
        --Depth;
    }

private:

    Lumen::UInt32 &Depth;
};

} // namespace

/**
 * Public
 */

Lumen::DevConsole::FConsoleInterpreter::FConsoleInterpreter ( FConsoleRegistry &InRegistry, const Bool bInAllowCheats ) noexcept
    : Registry( InRegistry ), bAllowCheats( bInAllowCheats )
{
    /* */
}

/* */

Lumen::DevConsole::FConsoleExecution Lumen::DevConsole::FConsoleInterpreter::Execute ( const FStringView InLine ) noexcept
{
    FConsoleExecution Execution;
    if ( Depth >= MaxDepth ) [[unlikely]]
    {
        Execution.Error.Emplace(
            Script::FScriptError{ .Code    = Script::EScriptErrorCode::Rejected,
                                  .Message = std::format( "lines nest more than {} levels deep", MaxDepth ) } );
        return Execution;
    }
    const FDepthScope NestingScope( Depth );

    Script::TScriptResult<TVector<FConsoleStatement>> Statements = TokenizeConsoleLine( InLine );
    if ( not Statements )
    {
        Execution.Error.Emplace( std::move( Statements ).Error() );
        return Execution;
    }

    /**
     * INFO: A statement may register or release entries, its own included: they are destroyed once the
     *       scope closes.
     */
    const FConsoleRegistry::FDispatchScope DispatchScope = Registry.BeginDispatch();
    for ( const FConsoleStatement &Statement : *Statements )
    {
        Script::TScriptResult<FString> Answer = ExecuteStatement( Statement );
        if ( not Answer )
        {
            Execution.Error.Emplace( std::move( Answer ).Error() );
            break;
        }
        if ( not Answer->empty() )
        {
            Execution.Answers.push_back( std::move( *Answer ) );
        }
    }
    return Execution;
}

/* */

Lumen::Bool Lumen::DevConsole::FConsoleInterpreter::IsAllowed ( const EConsoleFlags InFlags ) const noexcept
{
    return bAllowCheats or ( InFlags & EConsoleFlags::Cheat ) == EConsoleFlags::None;
}

/* */

Lumen::Script::TScriptResult<Lumen::FString>
Lumen::DevConsole::FConsoleInterpreter::ReadVariable ( const FStringView InName, const FConsoleVariable &InVariable ) noexcept
{
    if ( not IsAllowed( InVariable.Flags ) )
    {
        return Refuse( Script::EScriptErrorCode::PermissionDenied,
                       std::format( "'{}' is a cheat variable: enable DevConsole.bShowCheats to use it", InName ) );
    }

    LUMEN_EXPECT( Value, InVariable.Get( InVariable.Context ) );
    return std::format( "{} = {}", InName, FormatConsoleValue( Value ) );
}

/* */

Lumen::Script::TScriptResult<Lumen::FString> Lumen::DevConsole::FConsoleInterpreter::WriteVariable (
    const FStringView InName, const FConsoleVariable &InVariable, const FStringView InText ) noexcept
{
    if ( not IsAllowed( InVariable.Flags ) )
    {
        return Refuse( Script::EScriptErrorCode::PermissionDenied,
                       std::format( "'{}' is a cheat variable: enable DevConsole.bShowCheats to use it", InName ) );
    }
    if ( InVariable.Set == nullptr )
    {
        return Refuse( Script::EScriptErrorCode::ReadOnly, std::format( "'{}' is read-only", InName ) );
    }

    /**
     * INFO: Copied before the call: a setter may stop the module that registered the variable, which
     *       releases the entry (it is destroyed once the dispatch scope closes).
     */
    void *const Context = InVariable.Context;
    const auto Set      = InVariable.Set;

    Script::FCallArena Arena;
    LUMEN_TRY( Set( Context, Script::ParseLiteral( InText ), Arena ) );

    /** NOTE: Looked up again, since the setter may have released the variable. */
    const FConsoleVariable *const Current = Registry.FindVariable( InName );
    if ( Current == nullptr )
    {
        return std::format( "{} updated", InName );
    }
    return ReadVariable( InName, *Current );
}

/**
 * Private
 */

Lumen::Script::TScriptResult<Lumen::FString>
Lumen::DevConsole::FConsoleInterpreter::ExecuteStatement ( const FConsoleStatement &InStatement ) noexcept
{
    const FStringView Name = InStatement.front();

    if ( const FConsoleCommand *const Command = Registry.FindCommand( Name ); Command != nullptr )
    {
        if ( not IsAllowed( Command->Flags ) )
        {
            return Refuse( Script::EScriptErrorCode::PermissionDenied,
                           std::format( "'{}' is a cheat command: enable DevConsole.bShowCheats to use it", Name ) );
        }

        /**
         * INFO: Copied before the call: the command may stop the module that registered it.
         */
        void *const Context = Command->Context;
        const auto Execute  = Command->Execute;
        const TSpan<const FString> Arguments( InStatement.data() + 1, InStatement.size() - 1ULL );

        LUMEN_EXPECT( Result, Execute( Context, Arguments ) );
        return FormatConsoleValue( Result );
    }

    if ( const FConsoleVariable *const Variable = Registry.FindVariable( Name ); Variable != nullptr )
    {
        if ( InStatement.size() > 2ULL )
        {
            return Refuse( Script::EScriptErrorCode::InvalidArguments,
                           std::format( "'{}' takes one value, got {}", Name, InStatement.size() - 1ULL ) );
        }
        return InStatement.size() == 2ULL ? WriteVariable( Name, *Variable, InStatement[1] ) : ReadVariable( Name, *Variable );
    }
    return MakeUnexpected( MakeUnknownName( Name ) );
}

/* */

Lumen::Script::FScriptError Lumen::DevConsole::FConsoleInterpreter::MakeUnknownName ( const FStringView InName ) noexcept
{
    TVector<FString> Names;
    Registry.ForEachCommand( [&Names, this] ( const FStringView InCommand, const FConsoleCommand &InEntry )
    {
        if ( IsAllowed( InEntry.Flags ) )
        {
            Names.emplace_back( InCommand );
        }
    } );
    Registry.ForEachVariable( [&Names, this] ( const FStringView InVariable, const FConsoleVariable &InEntry )
    {
        if ( IsAllowed( InEntry.Flags ) )
        {
            Names.emplace_back( InVariable );
        }
    } );

    FString Message                    = std::format( "unknown command or variable '{}'", InName );
    const TVector<FString> Suggestions = CompleteConsolePrefix( Names, InName );
    if ( Suggestions.empty() )
    {
        Message += " (try 'help')";
    }
    else
    {
        Message += "; did you mean:";
        for ( USize Index = 0ULL; Index < Suggestions.size() and Index < MaxSuggestions; ++Index )
        {
            Message += Index == 0ULL ? " " : ", ";
            Message += Suggestions[Index];
        }
    }
    return Script::FScriptError{ .Code = Script::EScriptErrorCode::UnknownName, .Message = std::move( Message ) };
}
