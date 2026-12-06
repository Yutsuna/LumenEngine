/**
 * @file TextScanner.cpp
 * @brief Implements allocating text cleanup utilities.
 */

#include <String/TextScanner.hpp>

Lumen::FString Lumen::NormalizeNewlines ( const FStringView InSource ) noexcept
{
    FString Result;
    Result.reserve( InSource.size() );
    USize Offset = 0U;
    while ( Offset < InSource.size() )
    {
        if ( InSource[Offset] == '\r' )
        {
            if ( Offset + 1U < InSource.size() and InSource[Offset + 1U] == '\n' )
            {
                ++Offset;
            }
            Result.push_back( '\n' );
        }
        else
        {
            Result.push_back( InSource[Offset] );
        }
        ++Offset;
    }
    return Result;
}

Lumen::FString Lumen::StripCStyleComments ( const FStringView InSource ) noexcept
{
    FString Result( InSource );
    USize Offset = 0U;
    while ( Offset < Result.size() )
    {
        if ( Result[Offset] != '/' or Offset + 1U >= Result.size() )
        {
            ++Offset;
            continue;
        }
        if ( Result[Offset + 1U] == '/' )
        {
            while ( Offset < Result.size() and Result[Offset] != '\n' )
            {
                Result[Offset++] = ' ';
            }
            continue;
        }
        if ( Result[Offset + 1U] != '*' )
        {
            ++Offset;
            continue;
        }

        Result[Offset]      = ' ';
        Result[Offset + 1U] = ' ';
        Offset += 2U;
        while ( Offset < Result.size() )
        {
            if ( Result[Offset] == '*' and Offset + 1U < Result.size() and Result[Offset + 1U] == '/' )
            {
                Result[Offset]      = ' ';
                Result[Offset + 1U] = ' ';
                Offset += 2U;
                break;
            }
            if ( Result[Offset] != '\n' )
            {
                Result[Offset] = ' ';
            }
            ++Offset;
        }
    }
    return Result;
}
