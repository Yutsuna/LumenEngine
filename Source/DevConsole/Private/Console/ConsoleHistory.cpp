/**
 * @file ConsoleHistory.cpp
 * @brief Console history.
 */

#include <Console/ConsoleHistory.hpp>

#include <Algo/ForEach.hpp>

#include <Filesystem/File.hpp>

#include <String/StringUtils.hpp>
#include <String/TextScanner.hpp>

/**
 * Public
 */

Lumen::DevConsole::FConsoleHistory::FConsoleHistory ( const USize InCapacity ) noexcept : Capacity( InCapacity )
{
    /* */
}

/* */

void Lumen::DevConsole::FConsoleHistory::Add ( const FStringView InLine ) noexcept
{
    if ( Capacity == 0ULL or IsSpace( InLine ) or ( not Lines.empty() and Lines.back() == InLine ) )
    {
        return;
    }

    Lines.emplace_back( InLine );
    if ( Lines.size() > Capacity )
    {
        Lines.erase( Lines.begin() );
    }
}

/* */

Lumen::TSpan<const Lumen::FString> Lumen::DevConsole::FConsoleHistory::GetLines () const noexcept
{
    return Lines;
}

/* */

Lumen::TExpected<void, Lumen::Filesystem::EFileError>
Lumen::DevConsole::FConsoleHistory::Load ( Filesystem::IFileSystem &InFileSystem, const Filesystem::FPath &InFile ) noexcept
{
    const TExpected<FString, Filesystem::EFileError> Content = Filesystem::FFile::ReadAllText( InFileSystem, InFile );
    if ( not Content )
    {
        if ( Content.Error() == Filesystem::EFileError::NotFound )
        {
            return {};
        }
        return MakeUnexpected( Content.Error() );
    }

    FTextScanner Scanner( *Content );
    while ( not Scanner.AtEnd() )
    {
        Add( Scanner.ReadLine().Text );
    }
    return {};
}

/* */

Lumen::TExpected<void, Lumen::Filesystem::EFileError>
Lumen::DevConsole::FConsoleHistory::Save ( Filesystem::IFileSystem &InFileSystem, const Filesystem::FPath &InFile ) const noexcept
{
    FString Content;
    Algo::ForEach( Lines, [&Content] ( const FString &InLine )
    {
        if ( InLine.find( '\n' ) == FString::npos )
        {
            Content += InLine;
            Content += '\n';
        }
    } );
    return Filesystem::FFile::WriteAllText( InFileSystem, InFile, Content );
}
