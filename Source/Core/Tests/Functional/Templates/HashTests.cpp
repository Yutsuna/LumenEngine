/**
 * @file HashTests.cpp
 * @brief Contract tests for content hashing helpers.
 */

#include <Templates/Hash.hpp>
#include <Tests/UnitTest.hpp>

namespace Lumen
{

LUMEN_TEST( FHash, FNV1aKnownVectors )
{
    LUMEN_CHECK_EQ( FHash::BytesHash( TSpan<const Byte>() ), 0XCBF29CE484222325ULL );

    const FString SingleCharacter( "a" );
    const TSpan<const Byte> Bytes( reinterpret_cast<const Byte *>( SingleCharacter.data() ), SingleCharacter.size() );
    LUMEN_CHECK_EQ( FHash::BytesHash( Bytes ), 0XAF63DC4C8601EC8CULL );
}

LUMEN_TEST( FHash, EqualContentProducesEqualHash )
{
    const FString First( "layout(binding = 0) uniform sampler2D Source;" );
    const FString Second( First );
    LUMEN_CHECK_EQ( FHash::StringHash( FStringView( First ) ), FHash::StringHash( FStringView( Second ) ) );
}

LUMEN_TEST( FHash, DifferentContentProducesDifferentHash )
{
    LUMEN_CHECK_NOT_EQ( FHash::StringHash( "Alpha" ), FHash::StringHash( "Beta" ) );
}

LUMEN_TEST( FHash, CombineIsOrderSensitive )
{
    const UInt64 HashA = FHash::HashCombine( FHash::StringHash( "A" ), FHash::StringHash( "B" ) );
    const UInt64 HashB = FHash::HashCombine( FHash::StringHash( "B" ), FHash::StringHash( "A" ) );
    LUMEN_CHECK_NOT_EQ( HashA, HashB );
}

} // namespace Lumen
