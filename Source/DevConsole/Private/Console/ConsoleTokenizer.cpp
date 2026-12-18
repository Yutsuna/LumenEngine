/**
 * @file ConsoleTokenizer.cpp
 * @brief Console line tokenizer, built on the Core text scanner.
 */

#include <Console/ConsoleTokenizer.hpp>

#include <String/StringUtils.hpp>
#include <String/TextScanner.hpp>

#include <format>

/**
 * Private
 */

namespace
{

inline Lumen::TUnexpected<Lumen::Script::FScriptError> Unterminated ( const Lumen::FStringView InWhat,
                                                                      const Lumen::USize InColumn ) noexcept
{
    return Lumen::Script::MakeScriptFailure( Lumen::Script::EScriptErrorCode::InvalidArguments,
                                             std::format( "unterminated {} from column {}", InWhat, InColumn ) );
}

/* */

/** @brief Reads a quoted run (the scanner is on the opening quote) and appends its unescaped text. */
inline Lumen::Script::TScriptResult<void> ReadQuoted ( Lumen::FTextScanner &InOutScanner, Lumen::FString &InOutToken ) noexcept
{
    const Lumen::USize Column = InOutScanner.GetColumn();
    InOutScanner.Take();
    while ( not InOutScanner.AtEnd() )
    {
        const Lumen::AnsiChar Character = InOutScanner.Take();
        if ( Character == '"' )
        {
            return {};
        }
        if ( Character != '\\' or InOutScanner.AtEnd() )
        {
            InOutToken += Character;
            continue;
        }

        const Lumen::AnsiChar Escaped = InOutScanner.Take();
        switch ( Escaped )
        {
        case '"':
        case '\\':
            InOutToken += Escaped;
            break;
        case 'n':
            InOutToken += '\n';
            break;
        case 't':
            InOutToken += '\t';
            break;
        default:
            InOutToken += '\\';
            InOutToken += Escaped;
            break;
        }
    }
    return Unterminated( "quote", Column );
}

/* */

/**
 * @brief Reads a literal opened by '{' or '[' and appends it verbatim, up to the matching close.
 * @details Brackets inside a JSON string do not count; a mismatched closer is rejected.
 */
inline Lumen::Script::TScriptResult<void> ReadLiteral ( Lumen::FTextScanner &InOutScanner, Lumen::FString &InOutToken ) noexcept
{
    const Lumen::USize Column = InOutScanner.GetColumn();
    Lumen::TVector<Lumen::AnsiChar> Closers;
    Lumen::Bool bInString = false;

    while ( not InOutScanner.AtEnd() )
    {
        const Lumen::AnsiChar Character = InOutScanner.Take();
        InOutToken += Character;

        if ( bInString )
        {
            if ( Character == '\\' and not InOutScanner.AtEnd() )
            {
                InOutToken += InOutScanner.Take();
            }
            else if ( Character == '"' )
            {
                bInString = false;
            }
            continue;
        }

        if ( Character == '"' )
        {
            bInString = true;
        }
        else if ( Character == '{' or Character == '[' )
        {
            Closers.push_back( Character == '{' ? '}' : ']' );
        }
        else if ( Character == '}' or Character == ']' )
        {
            if ( Closers.empty() or Closers.back() != Character )
            {
                return Lumen::Script::MakeScriptFailure(
                    Lumen::Script::EScriptErrorCode::InvalidArguments,
                    std::format( "mismatched '{}' in literal from column {}", Character, Column ) );
            }
            Closers.pop_back();
            if ( Closers.empty() )
            {
                return {};
            }
        }
    }
    return Unterminated( "literal", Column );
}

/* */

/** @brief Whether InCharacter closes the statement it follows. */
inline Lumen::Bool EndsStatement ( const Lumen::AnsiChar InCharacter ) noexcept
{
    return InCharacter == ';' or InCharacter == '\n' or InCharacter == '\r';
}

/* */

inline Lumen::Bool EndsToken ( const Lumen::AnsiChar InCharacter ) noexcept
{
    return Lumen::IsBlank( InCharacter ) or EndsStatement( InCharacter );
}

} // namespace

/**
 * Public
 */

Lumen::Script::TScriptResult<Lumen::TVector<Lumen::DevConsole::FConsoleStatement>>
Lumen::DevConsole::TokenizeConsoleLine ( const FStringView InLine ) noexcept
{
    TVector<FConsoleStatement> Statements;
    FConsoleStatement Current;
    FTextScanner Scanner( InLine );

    const auto CloseStatement = [&] () noexcept
    {
        if ( not Current.empty() )
        {
            Statements.push_back( std::move( Current ) );
            Current.clear();
        }
    };

    while ( true )
    {
        Scanner.SkipInlineSpaces();
        if ( Scanner.AtEnd() )
        {
            break;
        }
        if ( EndsStatement( Scanner.Peek() ) )
        {
            Scanner.Take();
            CloseStatement();
            continue;
        }

        FString Token;
        while ( not Scanner.AtEnd() and not EndsToken( Scanner.Peek() ) )
        {
            const AnsiChar Next = Scanner.Peek();
            if ( Next == '"' )
            {
                LUMEN_TRY( ReadQuoted( Scanner, Token ) );
            }
            else if ( Token.empty() and ( Next == '{' or Next == '[' ) )
            {
                LUMEN_TRY( ReadLiteral( Scanner, Token ) );
            }
            else
            {
                Token += Scanner.Take();
            }
        }
        Current.push_back( std::move( Token ) );
    }
    CloseStatement();
    return Statements;
}
