/**
 * @file PathTests.cpp
 * @brief Functional tests for FPath normalization and formatting.
 */

#include <Tests/UnitTest.hpp>

#include <Filesystem/Path.hpp>

#include <format>

namespace Lumen
{

namespace
{

    LUMEN_TEST( CoreFilesystemPath, NormalizesSeparators )
    {
        const Filesystem::FPath Path( "Source\\Shaders//Fullscreen.vert" );

        LUMEN_CHECK_EQ( Path.ToString(), FString( "Source/Shaders/Fullscreen.vert" ) );
        LUMEN_CHECK_EQ( Path.GetFilename(), FStringView( "Fullscreen.vert" ) );
        LUMEN_CHECK_EQ( Path.GetExtension(), FStringView( "vert" ) );
        LUMEN_CHECK_EQ( Path.GetStem(), FStringView( "Fullscreen" ) );
    }

    LUMEN_TEST( CoreFilesystemPath, FormatsAsString )
    {
        const Filesystem::FPath Path( "Source/Shaders/Fullscreen.vert" );

        LUMEN_CHECK_EQ( std::format( "{}", Path ), FString( "Source/Shaders/Fullscreen.vert" ) );
        LUMEN_CHECK_EQ( std::format( "{}", Filesystem::FPath{} ), FString( "" ) );
    }

    LUMEN_TEST( CoreFilesystemPath, FormatsWithStringViewSpecifiers )
    {
        const Filesystem::FPath Path( "a/b.txt" );

        LUMEN_CHECK_EQ( std::format( "{:>12}", Path ), FString( "     a/b.txt" ) );
        LUMEN_CHECK_EQ( std::format( "{:.3}", Path ), FString( "a/b" ) );
    }

} // namespace

} // namespace Lumen
