/**
 * @file ConsoleInterpreter.cpp
 * @brief Console line execution.
 */

#include <Console/ConsoleInterpreter.hpp>

#include <Algo/ForEach.hpp>

#include <Console/ConsoleCompletion.hpp>
#include <Console/ConsoleError.hpp>
#include <Console/ConsoleFormat.hpp>

#include <Core/NonCopyable.hpp>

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

/** @brief The prompt outside any input mode. */
inline constexpr Lumen::FStringView DefaultPrompt = ">";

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

    /**
     * INFO: A statement may register or release entries, its own included: they are destroyed once the
     *       scope closes.
     */
    const FConsoleRegistry::FDispatchScope DispatchScope = Registry.BeginDispatch();
    if ( not ModeName.empty() )
    {
        return ExecuteInMode( InLine );
    }

    FStringView RawName;
    FStringView RawText;
    if ( const FConsoleCommand *const Raw = FindRawCommand( InLine, RawName, RawText ); Raw != nullptr )
    {
        Script::TScriptResult<FString> Answer = ExecuteRawCommand( RawName, *Raw, RawText );
        if ( not Answer )
        {
            Execution.Error.Emplace( std::move( Answer ).Error() );
        }
        else if ( not Answer->empty() )
        {
            Execution.Answers.push_back( std::move( *Answer ) );
        }
        return Execution;
    }

    Script::TScriptResult<TVector<FConsoleStatement>> Statements = TokenizeConsoleLine( InLine );
    if ( not Statements )
    {
        Execution.Error.Emplace( std::move( Statements ).Error() );
        return Execution;
    }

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
    return FString( DefaultPrompt );
}

/* */

Lumen::TVector<Lumen::FString> Lumen::DevConsole::FConsoleInterpreter::Complete ( const FStringView InLine ) noexcept
{
    TVector<FString> Completions;
    const FConsoleRegistry::FDispatchScope DispatchScope = Registry.BeginDispatch();

    /** NOTE: Each command answers with candidates for its text; the caller gets whole lines, prefix included. */
    const auto Extend = [&Completions] ( const FStringView InPrefix, const TVector<FString> &InCandidates ) noexcept
    {
        for ( const FString &Candidate : InCandidates )
        {
            Completions.push_back( FString( InPrefix ) + Candidate );
        }
    };

    if ( not ModeName.empty() )
    {
        const FConsoleCommand *const Command = Registry.FindCommand( ModeName );
        if ( Command != nullptr and Command->Complete != nullptr )
        {
            TVector<FString> Candidates;
            Command->Complete( Command->Context, InLine, Candidates );
            Extend( {}, Candidates );
        }
        return Completions;
    }

    const FStringView Line = InLine.substr( SkipWhitespace( InLine ) );
    const USize NameEnd    = Line.find_first_of( " \t" );

    FStringView RawName;
    FStringView RawText;
    const FConsoleCommand *const Raw = FindRawCommand( InLine, RawName, RawText );
    if ( Raw != nullptr and NameEnd != FStringView::npos )
    {
        if ( Raw->Complete != nullptr )
        {
            const FStringView Typed = Line.substr( NameEnd + SkipWhitespace( Line.substr( NameEnd ) ) );
            TVector<FString> Candidates;
            Raw->Complete( Raw->Context, Typed, Candidates );
            Extend( InLine.substr( 0ULL, InLine.size() - Typed.size() ), Candidates );
        }
        return Completions;
    }

    if ( NameEnd == FStringView::npos )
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
        Extend( InLine.substr( 0ULL, InLine.size() - Line.size() ), CompleteConsolePrefix( Names, Line ) );
        return Completions;
    }

    /** NOTE: A variable that lists its values completes the value being typed. */
    const FConsoleVariable *const Variable = Registry.FindVariable( Line.substr( 0ULL, NameEnd ) );
    if ( Variable != nullptr and IsAllowed( Variable->Flags ) and Variable->ListValues != nullptr )
    {
        const FStringView Typed = Line.substr( NameEnd + 1ULL );
        if ( Typed.find_first_of( " \t" ) == FStringView::npos )
        {
            TVector<FString> Values;
            Variable->ListValues( Variable->Context, Values );
            Extend( InLine.substr( 0ULL, InLine.size() - Typed.size() ), CompleteConsolePrefix( Values, Typed ) );
        }
    }
    return Completions;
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
        return MakeConsoleRefusal( Script::EScriptErrorCode::PermissionDenied,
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
        return MakeConsoleRefusal( Script::EScriptErrorCode::PermissionDenied,
                                   std::format( "'{}' is a cheat variable: enable DevConsole.bShowCheats to use it", InName ) );
    }
    if ( InVariable.Set == nullptr )
    {
        return MakeConsoleRefusal( Script::EScriptErrorCode::ReadOnly, std::format( "'{}' is read-only", InName ) );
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

const Lumen::DevConsole::FConsoleCommand *Lumen::DevConsole::FConsoleInterpreter::FindRawCommand ( const FStringView InLine,
                                                                                                   FStringView &OutName,
                                                                                                   FStringView &OutText ) noexcept
{
    const FStringView Line = InLine.substr( SkipWhitespace( InLine ) );
    const USize NameEnd    = Line.find_first_of( " \t" );
    OutName                = Line.substr( 0ULL, NameEnd );
    OutText                = NameEnd == FStringView::npos ? FStringView{} : TrimBlanks( Line.substr( NameEnd ) );

    const FConsoleCommand *const Command = Registry.FindCommand( OutName );
    const Bool bRaw = Command != nullptr and ( Command->Flags & EConsoleFlags::RawLine ) != EConsoleFlags::None;
    return bRaw ? Command : nullptr;
}

/* */

Lumen::DevConsole::FConsoleExecution Lumen::DevConsole::FConsoleInterpreter::ExecuteInMode ( const FStringView InLine ) noexcept
{
    FConsoleExecution Execution;
    const FString Mode = ModeName;
    if ( TrimBlanks( InLine ) == ExitModeLine )
    {
        ModeName.clear();
        Execution.Answers.push_back( std::format( "left the {} mode", Mode ) );
        return Execution;
    }

    const FConsoleCommand *const Command = Registry.FindCommand( Mode );
    if ( Command == nullptr )
    {
        ModeName.clear();
        Execution.Error.Emplace( Script::FScriptError{ .Code    = Script::EScriptErrorCode::Unavailable,
                                                       .Message = std::format( "'{}' is gone: back to the console", Mode ) } );
        return Execution;
    }

    Script::TScriptResult<FString> Answer = ExecuteRawCommand( Mode, *Command, InLine );
    if ( not Answer )
    {
        Execution.Error.Emplace( std::move( Answer ).Error() );
    }
    else if ( not Answer->empty() )
    {
        Execution.Answers.push_back( std::move( *Answer ) );
    }
    return Execution;
}

/* */

Lumen::Script::TScriptResult<Lumen::FString> Lumen::DevConsole::FConsoleInterpreter::ExecuteRawCommand (
    const FStringView InName, const FConsoleCommand &InCommand, const FStringView InText ) noexcept
{
    if ( not IsAllowed( InCommand.Flags ) )
    {
        return MakeConsoleRefusal( Script::EScriptErrorCode::PermissionDenied,
                                   std::format( "'{}' is a cheat command: enable DevConsole.bShowCheats to use it", InName ) );
    }

    /** NOTE: Typed alone, a command with a prompt takes over the lines that follow. */
    if ( TrimBlanks( InText ).empty() and ModeName.empty() and InCommand.GetPrompt != nullptr )
    {
        ModeName = FString( InName );
        return FString( std::format( "{} mode: {} leaves it", InName, ExitModeLine ) );
    }

    /**
     * INFO: Copied before the call: the command may stop the module that registered it.
     */
    void *const Context = InCommand.Context;
    const auto Execute  = InCommand.Execute;
    const FString Text( InText );

    LUMEN_EXPECT( Result, Execute( Context, TSpan<const FString>( &Text, 1ULL ) ) );
    return FormatConsoleValue( Result );
}

/* */

Lumen::Script::TScriptResult<Lumen::FString>
Lumen::DevConsole::FConsoleInterpreter::ExecuteStatement ( const FConsoleStatement &InStatement ) noexcept
{
    const FStringView Name = InStatement.front();

    if ( const FConsoleCommand *const Command = Registry.FindCommand( Name ); Command != nullptr )
    {
        if ( ( Command->Flags & EConsoleFlags::RawLine ) != EConsoleFlags::None )
        {
            return MakeConsoleRefusal(
                Script::EScriptErrorCode::InvalidArguments,
                std::format( "'{}' takes the rest of the line as written: it must start the line", Name ) );
        }
        if ( not IsAllowed( Command->Flags ) )
        {
            return MakeConsoleRefusal( Script::EScriptErrorCode::PermissionDenied,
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
            return MakeConsoleRefusal( Script::EScriptErrorCode::InvalidArguments,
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
    Registry.ForEachAllowed(
        [this] ( const EConsoleFlags InFlags ) noexcept
    {
        return IsAllowed( InFlags );
    }, [&Names] ( const FStringView InEntryName, const auto & ) noexcept
    {
        Names.emplace_back( InEntryName );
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
