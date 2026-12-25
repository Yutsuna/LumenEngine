/**
 * @file SharedLibraryTests.cpp
 * @brief The GLSL libraries every technique shares depend on no program of the engine.
 */

#include <Tests/UnitTest.hpp>

#include <Filesystem/Directory.hpp>
#include <Filesystem/File.hpp>
#include <Filesystem/Path.hpp>

#include <String/String.hpp>

#include <Templates/Expected.hpp>
#include <Templates/Optional.hpp>

namespace Lumen
{

namespace
{

    /**
     * INFO: Every directory under packaged Lumen/ is scanned recursively except PathTracing (the engine-internal
     *       path tracer itself), so a new library is covered as soon as it is packaged.
     */
    LUMEN_TEST( Shaders, SharedLibrariesDoNotDependOnThePathTracer )
    {
        const TOptional<Filesystem::FPath> ExecutableDirectory = Filesystem::GetExecutableDirectory();
        LUMEN_CHECK( ExecutableDirectory );

        USize DirectoryCount = 0ULL;
        USize FileCount      = 0ULL;
        USize DependentCount = 0ULL;
        Bool bAllVisited     = true;

        const auto Visited = Filesystem::FDirectory::ForEachEntry(
            *ExecutableDirectory / "Lumen", false, [&] ( const Filesystem::FPath &InPath, const Bool bInIsDirectory ) noexcept
        {
            if ( not bInIsDirectory or InPath.GetFilename() == "PathTracing" )
            {
                return;
            }

            ++DirectoryCount;
            const auto LibraryVisited = Filesystem::FDirectory::ForEachEntry(
                InPath, true,
                [&FileCount, &DependentCount] ( const Filesystem::FPath &InFile, const Bool bInFileIsDirectory ) noexcept
            {
                if ( bInFileIsDirectory )
                {
                    return;
                }

                const TExpected Text = Filesystem::FFile::ReadAllText( InFile );
                ++FileCount;
                if ( not Text or Text->contains( "Lumen/PathTracing/" ) or Text->contains( "LUMEN_PT_" ) )
                {
                    ++DependentCount;
                }
            } );
            if ( not LibraryVisited )
            {
                bAllVisited = false;
            }
        } );

        LUMEN_CHECK_HAS_VALUE( Visited );
        LUMEN_CHECK_TRUE( bAllVisited );
        LUMEN_CHECK_NOT_EQ( DirectoryCount, 0ULL );
        LUMEN_CHECK_NOT_EQ( FileCount, 0ULL );
        LUMEN_CHECK_EQ( DependentCount, 0ULL );
    }

} // namespace

} // namespace Lumen
