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

    const auto EndRow = [&] ( const USize InEnd, const USize InNextBegin ) noexcept
    {
        Rows.push_back( InText.substr( RowBegin, InEnd - RowBegin ) );
        RowBegin   = InNextBegin;
        RowColumns = 0ULL;
    };

    for ( USize Offset = 0ULL; Offset < InText.size(); )
    {
        const USize Begin = Offset;
        static_cast<void>( DecodeUTF8( InText, Offset ) );
        if ( InText[Begin] == '\n' )
        {
            EndRow( Begin, Offset );
            continue;
        }
        if ( RowColumns == Columns )
        {
            EndRow( Begin, Begin );
        }
        ++RowColumns;
    }
    Rows.push_back( InText.substr( RowBegin ) );
    return Rows;
}
