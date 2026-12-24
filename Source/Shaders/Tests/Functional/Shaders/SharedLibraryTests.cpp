/**
 * @file SharedLibraryTests.cpp
 * @brief The GLSL libraries every technique shares depend on no program of the engine.
 */

#include <Tests/UnitTest.hpp>

#include <Filesystem/Directory.hpp>
#include <Filesystem/File.hpp>
#include <Filesystem/Path.hpp>

#include <String/String.hpp>

#include <Templates/Array.hpp>
#include <Templates/Expected.hpp>
#include <Templates/Optional.hpp>

namespace Lumen
{

namespace
{

    /**
     * INFO: The libraries are found by directory, never by name: a new one is covered as soon as it is packaged.
     */
    LUMEN_TEST( Shaders, SharedLibrariesDoNotDependOnThePathTracer )
    {
        const TOptional<Filesystem::FPath> ExecutableDirectory = Filesystem::GetExecutableDirectory();
        LUMEN_CHECK( ExecutableDirectory );

        constexpr TArray<FStringView, 4> Libraries = { "Camera", "Color", "Lighting", "Material" };
        for ( const FStringView Library : Libraries )
        {
            USize FileCount      = 0ULL;
            USize DependentCount = 0ULL;

            const auto Visited = Filesystem::FDirectory::ForEachEntry(
                *ExecutableDirectory / "Lumen" / Library, false,
                [&FileCount, &DependentCount] ( const Filesystem::FPath &InPath, const Bool bInIsDirectory ) noexcept
            {
                if ( bInIsDirectory )
                {
                    return;
                }

                const TExpected Text = Filesystem::FFile::ReadAllText( InPath );
                ++FileCount;
                if ( not Text or Text->contains( "Lumen/PathTracing/" ) or Text->contains( "LUMEN_PT_" ) )
                {
                    ++DependentCount;
                }
            } );

            LUMEN_CHECK_HAS_VALUE( Visited );
            LUMEN_CHECK_NOT_EQ( FileCount, 0ULL );
            LUMEN_CHECK_EQ( DependentCount, 0ULL );
        }
    }

} // namespace

} // namespace Lumen
