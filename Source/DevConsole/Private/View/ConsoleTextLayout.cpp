/**
 * @file ConsoleTextLayout.cpp
 * @brief Text layout on a cell grid.
 */

#include <View/ConsoleTextLayout.hpp>

#include <Maths/Scalar.hpp>

#include <String/StringUtils.hpp>

/**
 * Public
 */

Lumen::USize Lumen::DevConsole::CountColumns ( const FStringView InText ) noexcept
{
    USize Columns = 0ULL;
    for ( USize Offset = 0ULL; Offset < InText.size(); ++Columns )
    {
        static_cast<void>( DecodeUTF8( InText, Offset ) );
    }
    return Columns;
}

/* */

Lumen::USize Lumen::DevConsole::CountWrappedRows ( const USize InLineColumns, const USize InColumns ) noexcept
{
    const USize Columns = Maths::Max<USize>( InColumns, 1ULL );
    return Maths::Max<USize>( ( InLineColumns + Columns - 1ULL ) / Columns, 1ULL );
}

/* */

Lumen::TVector<Lumen::FStringView> Lumen::DevConsole::WrapText ( const FStringView InText, const USize InColumns ) noexcept
{
    const USize Columns = Maths::Max<USize>( InColumns, 1ULL );

    TVector<FStringView> Rows;
    USize RowBegin   = 0ULL;
    USize RowColumns = 0ULL;

    /**
     * INFO: Ends the current row and moves to the next one.
     */

    const auto EndRow = [&] ( const USize InRowEnd, const USize InNextRowBegin ) noexcept
    {
        Rows.push_back( InText.substr( RowBegin, InRowEnd - RowBegin ) );
        RowBegin   = InNextRowBegin;
        RowColumns = 0ULL;
    };

    /**
     * INFO: For each character in the text, count the number of columns it takes up and end the row if necessary.
     */

    for ( USize Offset = 0ULL; Offset < InText.size(); )
    {
        const USize RowEnd = Offset;
        static_cast<void>( DecodeUTF8( InText, Offset ) );
        if ( InText[RowEnd] == '\n' )
        {
            EndRow( RowEnd, Offset );
            continue;
        }
        if ( RowColumns == Columns )
        {
            const USize NextRowBegin = RowEnd;
            EndRow( RowEnd, NextRowBegin );
        }
        ++RowColumns;
    }
    Rows.push_back( InText.substr( RowBegin ) );
    return Rows;
}
