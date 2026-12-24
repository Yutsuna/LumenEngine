/**
 * @file PathTests.cpp
 * @brief Functional tests for FPath normalization and formatting.
 */

#include <Tests/UnitTest.hpp>

#include <Filesystem/Directory.hpp>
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

    LUMEN_TEST( CoreFilesystemPath, AbsoluteRecognizesDriveAndRootedForms )
    {
        LUMEN_CHECK( Filesystem::FPath( "C:/Engine/Bin" ).IsAbsolute() );
        LUMEN_CHECK( Filesystem::FPath( "c:/Engine/Bin" ).IsAbsolute() );
        LUMEN_CHECK( Filesystem::FPath( "/Engine/Bin" ).IsAbsolute() );
        LUMEN_CHECK_FALSE( Filesystem::FPath( "C:Engine/Bin" ).IsAbsolute() );
        LUMEN_CHECK_FALSE( Filesystem::FPath( "Engine/Bin" ).IsAbsolute() );
        LUMEN_CHECK_FALSE( Filesystem::FPath{}.IsAbsolute() );
    }

    LUMEN_TEST( CoreFilesystemPath, DriveRootParentKeepsItsSlash )
    {
        LUMEN_CHECK_EQ( Filesystem::FPath( "C:/Game.exe" ).GetParent(), Filesystem::FPath( "C:/" ) );
        LUMEN_CHECK( Filesystem::FPath( "C:/Game.exe" ).GetParent().IsAbsolute() );
        LUMEN_CHECK_EQ( Filesystem::FPath( "C:/" ), Filesystem::FPath( "C:/" ) );
    }

    LUMEN_TEST( CoreFilesystemPath, ExecutableDirectoryIsAbsoluteAndExists )
    {
        const TOptional<Filesystem::FPath> Directory = Filesystem::GetExecutableDirectory();

        LUMEN_CHECK( Directory.HasValue() );
        if ( Directory )
        {
            LUMEN_CHECK( Directory->IsAbsolute() );
            LUMEN_CHECK( Filesystem::FDirectory::Exists( *Directory ) );
        }
    }

    LUMEN_TEST( CoreFilesystemPath, ExecutableResourceDirectoryIsNamedAfterTheExecutable )
    {
        const TOptional<Filesystem::FPath> Directory = Filesystem::GetExecutableDirectory();
        const TOptional<Filesystem::FPath> Resources = Filesystem::GetExecutableResourceDirectory();

        LUMEN_CHECK_TRUE( Directory.HasValue() and Resources.HasValue() );
        LUMEN_CHECK_EQ( *Resources, *Directory / "CoreTests.resources" );
    }

} // namespace

} // namespace Lumen
