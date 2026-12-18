/**
 * @file ConsoleLineEditorTests.cpp
 * @brief Editing, word moves and multi-line moves of the console input.
 */

#include <View/ConsoleLineEditor.hpp>

#include <Tests/UnitTest.hpp>

namespace Lumen
{

LUMEN_TEST( FConsoleLineEditor_Editing, TypesAndErasesAtTheCaretByCodePoint )
{
    DevConsole::FConsoleLineEditor Editor;
    Editor.SetText( "cafés" );
    Editor.EraseBackward();
    Editor.EraseBackward();
    LUMEN_CHECK_EQ( Editor.GetText(), "caf" );

    Editor.Insert( 0xE9U );
    LUMEN_CHECK_EQ( Editor.GetText(), "café" );

    Editor.MoveToLineStart();
    Editor.EraseBackward();
    Editor.EraseForward();
    LUMEN_CHECK_EQ( Editor.GetText(), "afé" );
    LUMEN_CHECK_EQ( Editor.GetTextBeforeCaret(), "" );

    Editor.Clear();
    Editor.EraseForward();
    LUMEN_CHECK_EQ( Editor.GetText(), "" );
}

LUMEN_TEST( FConsoleLineEditor_Editing, CompletionReplacesOnlyWhatStandsBeforeTheCaret )
{
    DevConsole::FConsoleLineEditor Editor;
    Editor.SetText( "Rend 5" );
    Editor.MoveLeft();
    Editor.MoveLeft();
    Editor.ReplaceBeforeCaret( "Renderer.Technique" );
    LUMEN_CHECK_EQ( Editor.GetText(), "Renderer.Technique 5" );
    LUMEN_CHECK_EQ( Editor.GetTextBeforeCaret(), "Renderer.Technique" );
}

LUMEN_TEST( FConsoleLineEditor_Moves, StopAtTheEndsAndAtWords )
{
    DevConsole::FConsoleLineEditor Editor;
    Editor.SetText( "set Max_Rate  30" );
    Editor.MoveRight();
    Editor.MoveWordLeft();
    LUMEN_CHECK_EQ( Editor.GetTextBeforeCaret(), "set Max_Rate  " );
    Editor.MoveWordLeft();
    LUMEN_CHECK_EQ( Editor.GetTextBeforeCaret(), "set " );
    Editor.MoveWordRight();
    LUMEN_CHECK_EQ( Editor.GetTextBeforeCaret(), "set Max_Rate" );
    Editor.MoveToLineStart();
    Editor.MoveLeft();
    Editor.MoveWordLeft();
    LUMEN_CHECK_EQ( Editor.GetTextBeforeCaret(), "" );
}

LUMEN_TEST( FConsoleLineEditor_Moves, GoFromLineToLineAndSayWhenThereIsNone )
{
    DevConsole::FConsoleLineEditor Editor;
    Editor.SetText( "first\nab\nthird" );
    LUMEN_CHECK_FALSE( Editor.MoveDown() );
    LUMEN_CHECK_TRUE( Editor.MoveUp() );
    LUMEN_CHECK_EQ( Editor.GetTextBeforeCaret(), "first\nab" );
    LUMEN_CHECK_TRUE( Editor.MoveUp() );
    LUMEN_CHECK_EQ( Editor.GetTextBeforeCaret(), "fi" );
    LUMEN_CHECK_FALSE( Editor.MoveUp() );

    Editor.MoveToLineEnd();
    LUMEN_CHECK_EQ( Editor.GetTextBeforeCaret(), "first" );
    LUMEN_CHECK_TRUE( Editor.MoveDown() );
    LUMEN_CHECK_EQ( Editor.GetTextBeforeCaret(), "first\nab" );
    Editor.MoveToLineStart();
    LUMEN_CHECK_EQ( Editor.GetTextBeforeCaret(), "first\n" );
}

} // namespace Lumen
