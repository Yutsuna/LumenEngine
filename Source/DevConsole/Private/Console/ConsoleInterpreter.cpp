/**
 * @file ConsoleInterpreter.cpp
 * @brief Console line execution.
 */

#include <Console/ConsoleInterpreter.hpp>

#include <Algo/ForEach.hpp>

#include <Console/ConsoleCompletion.hpp>
#include <Console/ConsoleFormat.hpp>

#include <Core/NonCopyable.hpp>

#include <Maths/Scalar.hpp>

#include <Services/ConsoleService.hpp>

#include <String/StringUtils.hpp>

#include <format>

/**
 * Private
 */

namespace
{

inline constexpr Lumen::USize MaxSuggestions = 5ULL;

/** @brief Typed on its own, it leaves the input mode. */
inline constexpr Lumen::FStringView ExitModeLine = ".exit";

/* */

/** @brief Keeps the nesting depth of the interpreter for the duration of one execution. */
class FDepthScope final : public Lumen::FNonCopyable
{
public:

    explicit FDepthScope ( Lumen::UInt32 &InOutDepth ) noexcept : Depth( InOutDepth )
    {
        ++Depth;
    }

    ~FDepthScope () noexcept
    {
        --Depth;
    }

private:

    Lumen::UInt32 &Depth;
};

/* */

/**
 * @struct FLineHead
 * @brief A line split after its first word, neither of them carrying the blanks between the two.
 */
struct FLineHead final
{
    Lumen::FStringView Name;
    Lumen::FStringView Text;
    Lumen::Bool bNameEnded = false; /**< Something follows the name, if only a blank. */
};

/* */

FLineHead SplitHead ( const Lumen::FStringView InLine ) noexcept
{
    constexpr Lumen::FStringView Spaces = " \t\n";

    const Lumen::FStringView Line = InLine.substr( Lumen::SkipWhitespace( InLine ) );
    const Lumen::USize NameEnd    = Line.find_first_of( Spaces );
    if ( NameEnd == Lumen::FStringView::npos )
    {
        return FLineHead{ .Name = Line, .Text = Line.substr( Line.size() ), .bNameEnded = false };
    }
    const Lumen::FStringView Text = Line.substr( NameEnd );
    return FLineHead{
        .Name = Line.substr( 0ULL, NameEnd ), .Text = Text.substr( Lumen::SkipWhitespace( Text ) ), .bNameEnded = true };
}

/* */

/** @brief What a command completes for the text typed so far. */
Lumen::TVector<Lumen::FString> CompleteText ( const Lumen::DevConsole::FConsoleCommand &InCommand,
                                              const Lumen::FStringView InText ) noexcept
{
    Lumen::TVector<Lumen::FString> Candidates;
    if ( InCommand.Complete != nullptr )
    {
        InCommand.Complete( InCommand.Context, InText, Candidates );
    }
    return Candidates;
}

/* */

/** @brief Whole lines from candidates for the end of InLine: whatever stands before InTyped is kept. */
Lumen::TVector<Lumen::FString> ExtendLine ( const Lumen::FStringView InLine,
                                            const Lumen::FStringView InTyped,
                                            Lumen::TVector<Lumen::FString> InCandidates ) noexcept
{
    const Lumen::FStringView Kept = InLine.substr( 0ULL, InLine.size() - InTyped.size() );
    Lumen::Algo::ForEach( InCandidates, [Kept] ( Lumen::FString &InOutCandidate )
    {
        InOutCandidate.insert( 0ULL, Kept );
    } );
    return InCandidates;
}

/* */

/** @brief Runs InCommand and words what it gave. */
Lumen::Script::TScriptResult<Lumen::FString> RunCommand ( const Lumen::DevConsole::FConsoleCommand &InCommand,
                                                          const Lumen::TSpan<const Lumen::FString> InArguments ) noexcept
{
    /**
     * INFO: The entry is not read past the call: the command may stop the module that registered it.
     */
    LUMEN_EXPECT( Result, InCommand.Execute( InCommand.Context, InArguments ) );
    return Lumen::DevConsole::FormatConsoleValue( Result );
}

} // namespace

/**
 * Public
 */

Lumen::Bool Lumen::DevConsole::FConsoleExecution::Record ( Script::TScriptResult<FString> InAnswer ) noexcept
{
    if ( not InAnswer )
    {
        Error.Emplace( std::move( InAnswer ).Error() );
        return false;
    }
    if ( not InAnswer->empty() )
    {
        Answers.push_back( std::move( *InAnswer ) );
    }
    return true;
}

/* */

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
        Execution.Record( Script::MakeScriptFailure( Script::EScriptErrorCode::Rejected,
                                                     std::format( "lines nest more than {} levels deep", MaxDepth ) ) );
        return Execution;
    }
    const FDepthScope NestingScope( Depth );

    /**
     * INFO: A statement may register or release entries, its own included: they are destroyed once the
     *       scope closes.
     */
    const FConsoleRegistry::FDispatchScope DispatchScope = Registry.BeginDispatch();
    if ( not ModeName.empty() )
    {
        Execution.Record( ExecuteInMode( InLine ) );
        return Execution;
    }

    const FLineHead Head = SplitHead( InLine );
    if ( const FConsoleCommand *const Raw = FindRawCommand( Head.Name ); Raw != nullptr )
    {
        Execution.Record( ExecuteRawCommand( Head.Name, *Raw, Head.Text ) );
        return Execution;
    }

    Script::TScriptResult<TVector<FConsoleStatement>> Statements = TokenizeConsoleLine( InLine );
    if ( not Statements )
    {
        Execution.Error.Emplace( std::move( Statements ).Error() );
        return Execution;
    }
    static_cast<void>( Algo::ForEachUntil( *Statements, [this, &Execution] ( const FConsoleStatement &InStatement ) noexcept
    {
        return not Execution.Record( ExecuteStatement( InStatement ) );
    } ) );
    return Execution;
}

/* */

Lumen::FString Lumen::DevConsole::FConsoleInterpreter::GetPrompt () noexcept
{
    if ( not ModeName.empty() )
    {
        const FConsoleCommand *const Command = Registry.FindCommand( ModeName );
        if ( Command != nullptr and Command->GetPrompt != nullptr )
        {
            return Command->GetPrompt( Command->Context );
        }

        /** NOTE: The command left (its module stopped): so does the mode. */
        ModeName.clear();
    }
    return FConsolePrompt{}.Text;
}

/* */

Lumen::TVector<Lumen::FString> Lumen::DevConsole::FConsoleInterpreter::Complete ( const FStringView InLine ) noexcept
{
    const FConsoleRegistry::FDispatchScope DispatchScope = Registry.BeginDispatch();

    if ( not ModeName.empty() )
    {
        const FConsoleCommand *const Command = Registry.FindCommand( ModeName );
        return Command != nullptr ? CompleteText( *Command, InLine ) : TVector<FString>{};
    }

    const FLineHead Head = SplitHead( InLine );
    if ( not Head.bNameEnded )
    {
        return ExtendLine( InLine, Head.Name, CompleteConsolePrefix( ListAllowedNames(), Head.Name ) );
    }
    const FConsoleCommand *const Raw = FindRawCommand( Head.Name );
    return ExtendLine( InLine, Head.Text,
                       Raw != nullptr ? CompleteText( *Raw, Head.Text ) : CompleteValue( Head.Name, Head.Text ) );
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
    LUMEN_TRY( RequireAllowed( "variable", InName, InVariable.Flags ) );
    LUMEN_EXPECT( Value, InVariable.Get( InVariable.Context ) );
    return std::format( "{} = {}", InName, FormatConsoleValue( Value ) );
}

/* */

Lumen::Script::TScriptResult<Lumen::FString> Lumen::DevConsole::FConsoleInterpreter::WriteVariable (
    const FStringView InName, const FConsoleVariable &InVariable, const FStringView InText ) noexcept
{
    LUMEN_TRY( RequireAllowed( "variable", InName, InVariable.Flags ) );
    if ( InVariable.Set == nullptr )
    {
        return Script::MakeScriptFailure( Script::EScriptErrorCode::ReadOnly, std::format( "'{}' is read-only", InName ) );
    }

    /**
     * INFO: Copied before the call: a setter may stop the module that registered the variable, which
     *       releases the entry (it is destroyed once the dispatch scope closes).
     */
    void *const Context = InVariable.Context;
    const auto Set      = InVariable.Set;

    Script::FCallArena Arena;
    Script::TScriptResult<void> Status = Set( Context, Script::FValue::MakeString( FString( InText ) ), Arena );
    if ( not Status and ( InText.starts_with( '{' ) or InText.starts_with( '[' ) ) )
    {
        Status = Set( Context, Script::ParseLiteral( InText ), Arena );
    }
    LUMEN_TRY( std::move( Status ) );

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

const Lumen::DevConsole::FConsoleCommand *
Lumen::DevConsole::FConsoleInterpreter::FindRawCommand ( const FStringView InName ) noexcept
{
    const FConsoleCommand *const Command = Registry.FindCommand( InName );
    const Bool bRaw = Command != nullptr and ( Command->Flags & EConsoleFlags::RawLine ) != EConsoleFlags::None;
    return bRaw ? Command : nullptr;
}

/* */

Lumen::Script::TScriptResult<Lumen::FString>
Lumen::DevConsole::FConsoleInterpreter::ExecuteInMode ( const FStringView InLine ) noexcept
{
    const FString Mode = ModeName;
    if ( TrimBlanks( InLine ) == ExitModeLine )
    {
        ModeName.clear();
        return std::format( "left the {} mode", Mode );
    }

    const FConsoleCommand *const Command = Registry.FindCommand( Mode );
    if ( Command == nullptr )
    {
        ModeName.clear();
        return Script::MakeScriptFailure( Script::EScriptErrorCode::Unavailable,
                                          std::format( "'{}' is gone: back to the console", Mode ) );
    }
    return ExecuteRawCommand( Mode, *Command, InLine );
}

/* */

Lumen::Script::TScriptResult<Lumen::FString> Lumen::DevConsole::FConsoleInterpreter::ExecuteRawCommand (
    const FStringView InName, const FConsoleCommand &InCommand, const FStringView InText ) noexcept
{
    LUMEN_TRY( RequireAllowed( "command", InName, InCommand.Flags ) );

    /** NOTE: Typed alone, a command with a prompt takes over the lines that follow. */
    if ( TrimBlanks( InText ).empty() and ModeName.empty() and InCommand.GetPrompt != nullptr )
    {
        ModeName = FString( InName );
        return std::format( "{} mode: {} leaves it", InName, ExitModeLine );
    }

    const FString Text( InText );
    return RunCommand( InCommand, TSpan<const FString>( &Text, 1ULL ) );
}

/* */

Lumen::Script::TScriptResult<Lumen::FString>
Lumen::DevConsole::FConsoleInterpreter::ExecuteStatement ( const FConsoleStatement &InStatement ) noexcept
{
    const FStringView Name = InStatement.front();
    const TSpan<const FString> Arguments( InStatement.data() + 1, InStatement.size() - 1ULL );

    if ( FindRawCommand( Name ) != nullptr )
    {
        return Script::MakeScriptFailure(
            Script::EScriptErrorCode::InvalidArguments,
            std::format( "'{}' takes the rest of the line as written: it must start the line", Name ) );
    }
    if ( const FConsoleCommand *const Command = Registry.FindCommand( Name ); Command != nullptr )
    {
        LUMEN_TRY( RequireAllowed( "command", Name, Command->Flags ) );
        return RunCommand( *Command, Arguments );
    }

    const FConsoleVariable *const Variable = Registry.FindVariable( Name );
    if ( Variable == nullptr )
    {
        return MakeUnknownName( Name );
    }
    if ( Arguments.size() > 1ULL )
    {
        return Script::MakeScriptFailure( Script::EScriptErrorCode::InvalidArguments,
                                          std::format( "'{}' takes one value, got {}", Name, Arguments.size() ) );
    }
    return Arguments.empty() ? ReadVariable( Name, *Variable ) : WriteVariable( Name, *Variable, Arguments.front() );
}

/* */

Lumen::TVector<Lumen::FString> Lumen::DevConsole::FConsoleInterpreter::CompleteValue ( const FStringView InName,
                                                                                       const FStringView InTyped ) noexcept
{
    TVector<FString> Values;
    const FConsoleVariable *const Variable = Registry.FindVariable( InName );
    if ( Variable != nullptr and IsAllowed( Variable->Flags ) and Variable->ListValues != nullptr )
    {
        Variable->ListValues( Variable->Context, Values );
    }
    return CompleteConsolePrefix( Values, InTyped );
}

/* */

Lumen::TVector<Lumen::FString> Lumen::DevConsole::FConsoleInterpreter::ListAllowedNames () noexcept
{
    TVector<FString> Names;
    Registry.ForEachAllowed(
        [this] ( const EConsoleFlags InFlags ) noexcept
    {
        return IsAllowed( InFlags );
    }, [&Names] ( const FStringView InEntryName, const auto & ) noexcept
    {
        Names.emplace_back( InEntryName );
    } );
    return Names;
}

/* */

Lumen::Script::TScriptResult<void> Lumen::DevConsole::FConsoleInterpreter::RequireAllowed (
    const FStringView InKind, const FStringView InName, const EConsoleFlags InFlags ) const noexcept
{
    if ( IsAllowed( InFlags ) )
    {
        return {};
    }
    return Script::MakeScriptFailure(
        Script::EScriptErrorCode::PermissionDenied,
        std::format( "'{}' is a cheat {}: enable DevConsole.bShowCheats to use it", InName, InKind ) );
}

/* */

Lumen::TUnexpected<Lumen::Script::FScriptError>
Lumen::DevConsole::FConsoleInterpreter::MakeUnknownName ( const FStringView InName ) noexcept
{
    const TVector<FString> Suggestions = CompleteConsolePrefix( ListAllowedNames(), InName );
    const TSpan<const FString> Shown =
        TSpan<const FString>( Suggestions ).first( Maths::Min( Suggestions.size(), MaxSuggestions ) );
    const FString Hint = Shown.empty() ? FString( " (try 'help')" ) : "; did you mean: " + JoinStrings( Shown, ", " );
    return Script::MakeScriptFailure( Script::EScriptErrorCode::UnknownName,
                                      std::format( "unknown command or variable '{}'{}", InName, Hint ) );
}
