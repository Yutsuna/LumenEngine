/**
 * @file FilesystemUtilsTests.cpp
 * @brief Functional tests for search-path resolution and injected file reads.
 */

#include <Tests/UnitTest.hpp>

#include <Filesystem/File.hpp>
#include <Filesystem/FilesystemUtils.hpp>
#include <Filesystem/MemoryFileSystem.hpp>

namespace Lumen
{

namespace
{

    LUMEN_TEST( CoreFilesystem, ResolveExistingPathUsesParentThenRoots )
    {
        Filesystem::FMemoryFileSystem FileSystem;
        static_cast<void>( FileSystem.AddFile( "Common/Math.glsl", "vec3 Tint();" ) );
        static_cast<void>( FileSystem.AddFile( "Source/Shaders/Fullscreen.vert", "void main() {}" ) );

        const TOptional<Filesystem::FPath> FromParent =
            Filesystem::ResolveExistingPath( FileSystem, "Math.glsl", "Common/Helpers.glsl", {} );
        LUMEN_CHECK( FromParent.HasValue() );
        if ( FromParent )
        {
            LUMEN_CHECK_EQ( FromParent->ToString(), FString( "Common/Math.glsl" ) );
        }

        const TVector<FString> Roots{ "Source/Shaders" };
        const TOptional<Filesystem::FPath> FromRoot = Filesystem::ResolveExistingPath( FileSystem, "Fullscreen.vert", Roots );
        LUMEN_CHECK( FromRoot.HasValue() );
        if ( FromRoot )
        {
            LUMEN_CHECK_EQ( FromRoot->ToString(), FString( "Source/Shaders/Fullscreen.vert" ) );
        }

        LUMEN_CHECK( not Filesystem::ResolveExistingPath( FileSystem, "Missing.glsl", Roots ).HasValue() );
    }

    LUMEN_TEST( CoreFilesystem, MemoryDirectoriesExistWhileAFileLiesUnderThem )
    {
        Filesystem::FMemoryFileSystem FileSystem;
        static_cast<void>( FileSystem.AddFile( "Programs/Nested/Stage.txt", "stage" ) );

        LUMEN_CHECK_TRUE( FileSystem.DirectoryExists( Filesystem::FPath( "Programs" ) ) );
        LUMEN_CHECK_TRUE( FileSystem.DirectoryExists( Filesystem::FPath( "Programs/" ) ) );
        LUMEN_CHECK_TRUE( FileSystem.DirectoryExists( Filesystem::FPath( "Programs/Nested" ) ) );
        LUMEN_CHECK_FALSE( FileSystem.DirectoryExists( Filesystem::FPath( "Program" ) ) );
        LUMEN_CHECK_FALSE( FileSystem.DirectoryExists( Filesystem::FPath( "Programs/Nested/Stage.txt" ) ) );
        LUMEN_CHECK_FALSE( FileSystem.DirectoryExists( Filesystem::FPath( "Absent" ) ) );
        LUMEN_CHECK_FALSE( FileSystem.DirectoryExists( Filesystem::FPath( "" ) ) );
    }

    LUMEN_TEST( CoreFilesystem, ReadAllTextUsesInjectedFilesystem )
    {
        Filesystem::FMemoryFileSystem FileSystem;
        static_cast<void>( FileSystem.AddFile( "Shader.frag", "#version 460 core\n" ) );

        const auto Text = Filesystem::FFile::ReadAllText( FileSystem, Filesystem::FPath( "Shader.frag" ) );
        LUMEN_CHECK( Text.HasValue() );
        if ( Text )
        {
            LUMEN_CHECK_EQ( *Text, FString( "#version 460 core\n" ) );
        }

        LUMEN_CHECK( not Filesystem::FFile::ReadAllText( FileSystem, Filesystem::FPath( "Missing.frag" ) ).HasValue() );
    }

} // namespace

} // namespace Lumen
