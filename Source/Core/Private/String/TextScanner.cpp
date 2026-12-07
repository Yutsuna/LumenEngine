/**
 * @file TextScanner.cpp
 * @brief Implements allocating text cleanup utilities.
 */

#include <String/TextScanner.hpp>

/**
 * Public
 */

Lumen::FString Lumen::NormalizeNewlines ( const FStringView InSource ) noexcept
{
    FString Result;
    Result.reserve( InSource.size() );
    USize Offset = 0U;
    while ( Offset < InSource.size() )
    {
        if ( InSource.at( Offset ) == '\r' )
        {
            if ( Offset + 1U < InSource.size() and InSource.at( Offset + 1U ) == '\n' )
            {
                ++Offset;
            }
            Result.push_back( '\n' );
        }
        else
        {
            Result.push_back( InSource.at( Offset ) );
        }
        ++Offset;
    }
    return Result;
}

/* */

Lumen::FString Lumen::StripCStyleComments ( const FStringView InSource ) noexcept
{
    FString Result( InSource );
    USize Offset = 0U;
    while ( Offset < Result.size() )
    {
        if ( Result.at( Offset ) != '/' or Offset + 1U >= Result.size() )
        {
            ++Offset;
            continue;
        }
        if ( Result.at( Offset + 1U ) == '/' )
        {
            while ( Offset < Result.size() and Result.at( Offset ) != '\n' )
            {
                Result.at( Offset++ ) = ' ';
            }
            continue;
        }
        if ( Result.at( Offset + 1U ) != '*' )
        {
            ++Offset;
            continue;
        }

        Result.at( Offset )      = ' ';
        Result.at( Offset + 1U ) = ' ';
        Offset += 2U;
        while ( Offset < Result.size() )
        {
            if ( Result.at( Offset ) == '*' and Offset + 1U < Result.size() and Result.at( Offset + 1U ) == '/' )
            {
                Result.at( Offset )      = ' ';
                Result.at( Offset + 1U ) = ' ';
                Offset += 2U;
                break;
            }
            if ( Result.at( Offset ) != '\n' )
            {
                Result.at( Offset ) = ' ';
            }
            ++Offset;
        }
    }
    return Result;
}
