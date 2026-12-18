/**
 * @file ConsoleLineEditor.cpp
 * @brief Console line editing.
 */

#include <View/ConsoleLineEditor.hpp>

#include <Maths/Scalar.hpp>

#include <String/StringUtils.hpp>

/**
 * Private
 */

namespace
{

inline constexpr Lumen::UInt32 LineBreak = static_cast<Lumen::UInt32>( '\n' );

/** @brief What a malformed byte becomes. */
inline constexpr Lumen::UInt32 ReplacementPoint = 0xFFFDU;

/* */

Lumen::TVector<Lumen::UInt32> Decode ( const Lumen::FStringView InText ) noexcept
{
    Lumen::TVector<Lumen::UInt32> CodePoints;
    CodePoints.reserve( InText.size() );
    for ( Lumen::USize Offset = 0ULL; Offset < InText.size(); )
    {
        CodePoints.push_back( Lumen::DecodeUTF8( InText, Offset ).ValueOr( ReplacementPoint ) );
    }
    return CodePoints;
}

/* */

/** @brief Whether InCodePoint belongs to a word: an identifier character, or anything beyond ASCII. */
inline Lumen::Bool IsWordPoint ( const Lumen::UInt32 InCodePoint ) noexcept
{
    if ( InCodePoint >= 0x80U )
    {
        return true;
    }
    const Lumen::AnsiChar Character = static_cast<Lumen::AnsiChar>( InCodePoint );
    return Lumen::IsAlphaNumeric( Character ) or Character == '_';
}

} // namespace

/**
 * Public
 */

void Lumen::DevConsole::FConsoleLineEditor::SetText ( const FStringView InText ) noexcept
{
    CodePoints = Decode( InText );
    Caret      = CodePoints.size();
}

/* */

void Lumen::DevConsole::FConsoleLineEditor::ReplaceBeforeCaret ( const FStringView InText ) noexcept
{
    TVector<UInt32> Text = Decode( InText );
    const USize NewCaret = Text.size();
    Text.insert( Text.end(), CodePoints.begin() + static_cast<ISize>( Caret ), CodePoints.end() );
    CodePoints = std::move( Text );
    Caret      = NewCaret;
}

/* */

void Lumen::DevConsole::FConsoleLineEditor::Clear () noexcept
{
    CodePoints.clear();
    Caret = 0ULL;
}

/* */

void Lumen::DevConsole::FConsoleLineEditor::Insert ( const UInt32 InCodePoint ) noexcept
{
    CodePoints.insert( CodePoints.begin() + static_cast<ISize>( Caret ), InCodePoint );
    ++Caret;
}

/* */

void Lumen::DevConsole::FConsoleLineEditor::EraseBackward () noexcept
{
    if ( Caret > 0ULL )
    {
        --Caret;
        EraseForward();
    }
}

/* */

void Lumen::DevConsole::FConsoleLineEditor::EraseForward () noexcept
{
    if ( Caret < CodePoints.size() )
    {
        CodePoints.erase( CodePoints.begin() + static_cast<ISize>( Caret ) );
    }
}

/* */

void Lumen::DevConsole::FConsoleLineEditor::MoveLeft () noexcept
{
    if ( Caret > 0ULL )
    {
        --Caret;
    }
}

/* */

void Lumen::DevConsole::FConsoleLineEditor::MoveRight () noexcept
{
    if ( Caret < CodePoints.size() )
    {
        ++Caret;
    }
}

/* */

void Lumen::DevConsole::FConsoleLineEditor::MoveWordLeft () noexcept
{
    while ( Caret > 0ULL and not IsWordPoint( CodePoints[Caret - 1ULL] ) )
    {
        --Caret;
    }
    while ( Caret > 0ULL and IsWordPoint( CodePoints[Caret - 1ULL] ) )
    {
        --Caret;
    }
}

/* */

void Lumen::DevConsole::FConsoleLineEditor::MoveWordRight () noexcept
{
    while ( Caret < CodePoints.size() and not IsWordPoint( CodePoints[Caret] ) )
    {
        ++Caret;
    }
    while ( Caret < CodePoints.size() and IsWordPoint( CodePoints[Caret] ) )
    {
        ++Caret;
    }
}

/* */

void Lumen::DevConsole::FConsoleLineEditor::MoveToLineStart () noexcept
{
    Caret = FindLineStart( Caret );
}

/* */

void Lumen::DevConsole::FConsoleLineEditor::MoveToLineEnd () noexcept
{
    Caret = FindLineEnd( Caret );
}

/* */

Lumen::Bool Lumen::DevConsole::FConsoleLineEditor::MoveUp () noexcept
{
    const USize Start = FindLineStart( Caret );
    if ( Start == 0ULL )
    {
        return false;
    }
    const USize PreviousEnd = Start - 1ULL;
    Caret                   = Maths::Min( FindLineStart( PreviousEnd ) + ( Caret - Start ), PreviousEnd );
    return true;
}

/* */

Lumen::Bool Lumen::DevConsole::FConsoleLineEditor::MoveDown () noexcept
{
    const USize End = FindLineEnd( Caret );
    if ( End == CodePoints.size() )
    {
        return false;
    }
    const USize NextStart = End + 1ULL;
    Caret                 = Maths::Min( NextStart + ( Caret - FindLineStart( Caret ) ), FindLineEnd( NextStart ) );
    return true;
}

/* */

Lumen::FString Lumen::DevConsole::FConsoleLineEditor::GetText () const noexcept
{
    return Encode( CodePoints.size() );
}

/* */

Lumen::FString Lumen::DevConsole::FConsoleLineEditor::GetTextBeforeCaret () const noexcept
{
    return Encode( Caret );
}

/**
 * Private
 */

Lumen::USize Lumen::DevConsole::FConsoleLineEditor::FindLineStart ( const USize InIndex ) const noexcept
{
    USize Start = InIndex;
    while ( Start > 0ULL and CodePoints[Start - 1ULL] != LineBreak )
    {
        --Start;
    }
    return Start;
}

/* */

Lumen::USize Lumen::DevConsole::FConsoleLineEditor::FindLineEnd ( const USize InIndex ) const noexcept
{
    USize End = InIndex;
    while ( End < CodePoints.size() and CodePoints[End] != LineBreak )
    {
        ++End;
    }
    return End;
}

/* */

Lumen::FString Lumen::DevConsole::FConsoleLineEditor::Encode ( const USize InCount ) const noexcept
{
    FString Text;
    for ( USize Index = 0ULL; Index < InCount; ++Index )
    {
        AppendUTF8( Text, CodePoints[Index] );
    }
    return Text;
}
